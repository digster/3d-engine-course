// engine/src/scene/physics_scene.cpp — see physics_scene.hpp. Lesson 9.14.
#include <engine/scene/physics_scene.hpp>

#include <engine/asset/asset_store.hpp>
#include <engine/core/timeline.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/registry.hpp>
#include <engine/gfx/mesh.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/math/bounds.hpp>
#include <engine/math/transform.hpp>
#include <engine/scene/component_types.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace engine {
namespace {

constexpr std::array<std::string_view, 2> k_forms{"box", "ball"};
constexpr float k_knock_speed = 0.6f;   // metres a second. What lies there falls by 0.16 in each step and is held, and that is no knock
constexpr phys::contact_material k_shoe{0.0f, 0.3f};

/// The nearest `T` at `e` or above it.
template <typename T>
[[nodiscard]] ecs::entity owner_with(ecs::registry& world, ecs::entity e)
{
    while (world.alive(e) && !world.has<T>(e))
    {
        const ecs::parent* const p = world.get<ecs::parent>(e);
        e = p != nullptr ? p->value : ecs::null_entity;
    }
    return e;
}

[[nodiscard]] float foot_of(const phys::character_config& cfg) { return cfg.skin + cfg.radius + cfg.half_height; }

} // namespace

void add_physics_components(component_types& types)
{
    types.add<solid>("solid", {field<&solid::friction>("friction")});
    types.add<falling>("falling", {choice_field<&falling::form>("form", k_forms),
                                   field<&falling::mass>("mass"),
                                   field<&falling::friction>("friction"),
                                   field<&falling::bounce>("bounce")});
}

physics_scene::physics_scene(ecs::registry& world, const asset_store& assets)
    : world_(world),
      assets_(assets)
{}

void physics_scene::begin()
{
    ENGINE_ZONE("physics_scene::begin");
    bodies_.clear();
    shapes_.clear();
    entity_.clear();
    kind_.clear();
    before_.clear();
    middle_.clear();
    walkers_.clear();
    cache_.clear();
    solver_.clear();
    triangle_owner_.clear();
    triangle_friction_.clear();
    knocks_.clear();

    const auto add = [&](const phys::rigid_body& b, const phys::shape& s, ecs::entity e, const falling& how, vec3 middle) {
        (void)bodies_.add(b);
        shapes_.push_back(s);
        entity_.push_back(e);
        kind_.push_back(how);
        before_.push_back({b.state.position, b.orientation});
        middle_.push_back(middle);
    };
    // The level is one body without a shape of its own: it is what the solver pushes against.
    add(phys::make_fixed({}), phys::no_shape(), ecs::null_entity, {}, {});

    // Everything solid, in the world, in one mesh. And the box round each thing that falls, in that thing's own axes.
    std::vector<vec3> corners;
    std::vector<std::uint32_t> indices;
    std::unordered_map<std::uint32_t, aabb> boxes;
    world_.view<ecs::world_transform, renderable>().each([&](ecs::entity e, const ecs::world_transform& at, const renderable& what) {
        const mesh_data* const mesh = assets_.mesh_at(what.mesh);
        if (mesh == nullptr) { return; }
        if (const ecs::entity f = owner_with<falling>(world_, e); f.valid())
        {
            const transform place = transform_from_affine(world_.get<ecs::world_transform>(f)->matrix).value;
            const mat4 mine = inverse_affine(parent_from_local({.position = place.position, .rotation = place.rotation})) * at.matrix;
            boxes[f.bits].expand(transformed(bounds_of(mesh->vertices), mine));
            return;
        }
        const ecs::entity s = owner_with<solid>(world_, e);
        if (!s.valid()) { return; }
        const float friction = world_.get<solid>(s)->friction;
        const auto base = static_cast<std::uint32_t>(corners.size());
        for (const vec3 v : mesh->vertices) { corners.push_back(xyz(at.matrix * point(v))); }
        const bool mirrored = determinant(linear_of(at.matrix)) < 0.0f;   // then what was the outside is the inside now
        for (std::size_t i = 0; i + 2 < mesh->indices.size(); i += 3)
        {
            indices.push_back(base + mesh->indices[i]);
            indices.push_back(base + mesh->indices[i + (mirrored ? 2 : 1)]);
            indices.push_back(base + mesh->indices[i + (mirrored ? 1 : 2)]);
            triangle_owner_.push_back(s);
            triangle_friction_.push_back(friction);
        }
    });
    (void)level_.build(corners, std::span<const std::uint32_t>{indices});
    statics_ = {phys::static_mesh{&level_, 0}};

    world_.view<ecs::world_transform, falling>().each([&](ecs::entity e, const ecs::world_transform& at, const falling& how) {
        const auto box = boxes.find(e.bits);
        if (box == boxes.end() || box->second.empty()) { return; }        // there is nothing to see, so what should fall?
        const transform place = transform_from_affine(at.matrix).value;
        const vec3 half = box->second.extent() * 0.5f;
        const vec3 middle = box->second.centre();
        const vec3 centre = place.position + rotate(place.rotation, middle);
        const float radius = std::max({half.x, half.y, half.z});
        const float mass = std::max(how.mass, 0.01f);
        phys::rigid_body b = how.form == falling_form::ball ? phys::make_sphere(centre, mass, radius) : phys::make_box(centre, mass, half);
        b.orientation = place.rotation;
        add(b, how.form == falling_form::ball ? phys::sphere_shape(radius) : phys::box_shape(half), e, how, middle);
    });
    index_bodies();
}

/// The bodies as the queries and the next step will both see them.
void physics_scene::index_bodies()
{
    proxies_.clear();
    const auto bodies = bodies_.bodies();
    for (std::size_t i = 0; i < bodies.size(); ++i)
    {
        proxies_.push_back({phys::bounds_of(shapes_[i], bodies[i].state.position, bodies[i].orientation), static_cast<std::uint32_t>(i)});
    }
    grid_.build(proxies_, {});
}

void physics_scene::find_contacts()
{
    const auto bodies = bodies_.bodies();
    const auto material = [&](std::uint32_t i) { return entity_[i].valid() ? phys::contact_material{kind_[i].bounce, kind_[i].friction} : k_shoe; };
    const auto placed = [&](std::uint32_t i) { return phys::place(shapes_[i], bodies[i].state.position, bodies[i].orientation); };
    contacts_.clear();

    // Body against body: the pairs of the grid from the end of the last step. Nothing has moved since.
    for (const phys::broadphase_pair& p : grid_.pairs())
    {
        if (bodies[p.a].kind != phys::body_kind::dynamic && bodies[p.b].kind != phys::body_kind::dynamic) { continue; }
        const phys::placed_shape x = placed(p.a);
        const phys::placed_shape y = placed(p.b);
        const phys::contact_manifold m = phys::collide_manifold(x.view(), y.view());
        if (m.count > 0) { contacts_.push_back({p.a, p.b, phys::pair_key(p.a, p.b), phys::combine_material(material(p.a), material(p.b)), m}); }
    }
    // Body against level: each triangle that it touches has a manifold of its own (8.14).
    for (std::uint32_t i = 1; i < bodies.size(); ++i)
    {
        if (bodies[i].kind != phys::body_kind::dynamic || bodies[i].sleeping) { continue; }
        const phys::placed_shape s = placed(i);
        mesh_contacts_.clear();
        (void)phys::collide_mesh(s.view(), level_, mesh_contacts_);
        for (const phys::mesh_contact& c : mesh_contacts_)
        {
            const phys::contact_material ground{kind_[i].bounce, triangle_friction_[c.triangle]};
            contacts_.push_back({i, 0, phys::mesh_pair_key(i, 0, c.triangle), phys::combine_material(material(i), ground), c.manifold});
        }
    }
}

/// Was that a knock? One for each pair is enough, the hardest.
void physics_scene::remember_knock(const pair_contact& c)
{
    const auto bodies = bodies_.bodies();
    const phys::contact_point& p = c.manifold.points[0];
    const float speed = std::fabs(dot(phys::contact_velocity(bodies[c.a], bodies[c.b], p.position), c.manifold.normal));
    if (speed < k_knock_speed) { return; }
    const bool swap = !entity_[c.a].valid();
    const std::uint32_t a = swap ? c.b : c.a;
    const std::uint32_t b = swap ? c.a : c.b;
    if (!entity_[a].valid()) { return; }
    for (knock& k : knocks_)
    {
        if (k.a == entity_[a] && k.b == entity_[b])
        {
            if (speed > k.speed) { k = {k.a, k.b, p.position, speed}; }
            return;
        }
    }
    knocks_.push_back({entity_[a], entity_[b], p.position, speed});
}

void physics_scene::step(float h)
{
    ENGINE_ZONE("physics_scene::step");
    knocks_.clear();
    for (std::size_t i = 0; i < entity_.size(); ++i) { before_[i] = {bodies_.bodies()[i].state.position, bodies_.bodies()[i].orientation}; }
    // A walker is no rigid body. It has one that is led to where the walker is, so that others feel it (8.13).
    for (const somebody& w : walkers_) { phys::steer_proxy(bodies_.bodies()[w.proxy], w.self.position, h); }

    bodies_.integrate_velocities(h);
    find_contacts();
    cache_.begin_frame();
    for (pair_contact& c : contacts_)
    {
        if (const phys::contact_manifold* const old = cache_.find(c.key)) { (void)phys::carry_impulses(c.manifold, *old); }
        remember_knock(c);
    }
    solver_.begin(bodies_.bodies());
    for (pair_contact& c : contacts_) { solver_.add(c.a, c.b, c.manifold, c.material); }
    phys::solver_config cfg;
    cfg.restitution_bias = bodies_.gravity() * h;
    (void)solver_.solve(h, cfg);
    for (const pair_contact& c : contacts_) { cache_.store(c.key, c.manifold); }
    (void)cache_.end_frame();
    (void)bodies_.integrate_positions(h);
    index_bodies();
}

void physics_scene::place(float alpha)
{
    for (std::size_t i = 1; i < entity_.size(); ++i)
    {
        transform* const t = world_.get<transform>(entity_[i]);
        if (t == nullptr) { continue; }                                    // it is gone from the world, or a walker's
        const phys::rigid_body& b = bodies_.bodies()[i];
        const quat turn = quat_nlerp(before_[i].orientation, b.orientation, alpha);
        const vec3 at = lerp(before_[i].position, b.state.position, alpha) - rotate(turn, middle_[i]);
        const ecs::parent* const p = world_.get<ecs::parent>(entity_[i]);
        const ecs::world_transform* const above = p != nullptr ? world_.get<ecs::world_transform>(p->value) : nullptr;
        if (above == nullptr)
        {
            t->position = at;
            t->rotation = turn;
            continue;
        }
        t->position = xyz(inverse_affine(above->matrix) * point(at));
        t->rotation = conjugate(transform_from_affine(above->matrix).value.rotation) * turn;
    }
}

std::size_t physics_scene::add_walker(vec3 feet, const phys::character_config& cfg)
{
    somebody w;
    w.cfg = cfg;
    w.self.position = w.before = feet + vec3{0.0f, foot_of(cfg), 0.0f};
    w.self.grounded = true;
    w.proxy = static_cast<std::uint32_t>(entity_.size());
    (void)bodies_.add(phys::make_kinematic(w.self.position, {}));
    shapes_.push_back(phys::capsule_shape(cfg.radius, cfg.half_height));
    entity_.push_back(ecs::null_entity);
    kind_.push_back({});
    before_.push_back({w.self.position, {}});
    middle_.push_back({});
    walkers_.push_back(w);
    index_bodies();
    return walkers_.size() - 1;
}

void physics_scene::walk(std::size_t walker, vec3 wish, float jump, float h)
{
    ENGINE_ZONE("physics_scene::walk");
    auto& w = walkers_[walker];
    const float g = -bodies_.gravity().y;
    w.before = w.self.position;
    if (w.self.grounded) { w.velocity.y = jump > 0.0f ? phys::jump_speed(g, jump) : 0.0f; }
    w.velocity.x = wish.x;
    w.velocity.z = wish.z;
    w.velocity.y -= g * h;

    phys::character_world around;
    around.bodies = bodies_.bodies();
    around.shapes = shapes_;
    around.meshes = statics_;
    around.grid = &grid_;
    around.self = w.proxy;
    around.spin = bodies_.spin();
    const phys::move_report r = phys::move_character(w.self, w.velocity * h, h, around, w.cfg);
    if ((w.self.grounded && w.velocity.y < 0.0f) || (r.hit_ceiling && w.velocity.y > 0.0f)) { w.velocity.y = 0.0f; }
}

vec3 physics_scene::feet(std::size_t walker, float alpha) const
{
    const auto& w = walkers_[walker];
    return lerp(w.before, w.self.position, alpha) - vec3{0.0f, foot_of(w.cfg), 0.0f};
}

void physics_scene::put_walker(std::size_t walker, vec3 feet)
{
    auto& w = walkers_[walker];
    w.self = {};
    w.self.position = w.before = feet + vec3{0.0f, foot_of(w.cfg), 0.0f};
    w.velocity = {};
    bodies_.bodies()[w.proxy].state.position = w.self.position;
    index_bodies();
}

ecs::entity physics_scene::entity_of(std::uint32_t body, std::uint32_t triangle) const
{
    if (body == 0) { return triangle < triangle_owner_.size() ? triangle_owner_[triangle] : ecs::null_entity; }
    return body < entity_.size() ? entity_[body] : ecs::null_entity;
}

phys::rigid_body* physics_scene::body_of(ecs::entity e)
{
    const auto it = std::find(entity_.begin(), entity_.end(), e);
    return e.valid() && it != entity_.end() ? &bodies_.bodies()[static_cast<std::size_t>(it - entity_.begin())] : nullptr;
}

} // namespace engine
