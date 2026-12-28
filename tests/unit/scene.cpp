// tests/unit/scene.cpp — Lesson 9.8.
//
// A level that has been saved wrongly is found weeks later, when the only good copy is gone. So:
// what is written comes back, twice the same; what is lost is said; and no file, however damaged,
// brings the program down.
#include "check.hpp"

#include <engine/asset/asset_store.hpp>
#include <engine/core/arena.hpp>
#include <engine/core/text_tree.hpp>
#include <engine/ecs/camera.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/cubemap.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/scene/scene_file.hpp>

#include <bit>
#include <clocale>
#include <cmath>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <sys/resource.h>
#endif

using namespace engine;
using test::for_random;
using test::rng;

namespace {

/// What a game might have: every kind of field, and things the engine has never heard of.
enum class mood
{
    calm,
    cross
};
constexpr std::string_view k_moods[] = {"calm", "cross"};
struct gadget
{
    bool on = false;
    int count = 3;
    float speed = 0.5f;
    float turn = 0.0f;   // radians
    vec3 axis{0.0f, 1.0f, 0.0f};
    quat facing = quat::identity();
    linear_rgb glow{0.0f, 0.0f, 0.0f};
    Uint32 paint = 0xFFFFFFFFu;
    mood temper = mood::calm;
    std::string label{};
    ecs::entity target{};
};
struct forgotten
{
    int anything = 0;
};

component_types all_types()
{
    component_types t;
    add_engine_components(t);
    t.add<gadget>("gadget", {field<&gadget::on>("on"), field<&gadget::count>("count"), field<&gadget::speed>("speed").formerly("velocity"),
                             angle_field<&gadget::turn>("turn"), field<&gadget::axis>("axis"), field<&gadget::facing>("facing"),
                             field<&gadget::glow>("glow"), field<&gadget::paint>("paint"), choice_field<&gadget::temper>("temper", k_moods),
                             field<&gadget::label>("label"), field<&gadget::target>("target")});
    return t;
}

const component_types k_types = all_types();

/// A world with its store, from text. `report` has what was wrong.
struct loaded
{
    ecs::registry world;
    asset_store store{search_path{}};
    scene_report report;

    loaded()
    {
        store.paths().add_root("assets");
        (void)store.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
    }
    explicit loaded(std::string_view text)
        : loaded()
    {
        report = read_scene(text, world, store, k_types);
    }

    std::string write()
    {
        scene_report r;
        std::string text = write_scene(world, store, k_types, r);
        for (const scene_problem& p : r.problems) { CHECK_EQ(p.what, std::string{}); }
        return text;
    }
};

[[nodiscard]] std::string words(const text_node* n)
{
    std::string out;
    for (; n != nullptr; n = n->next)
    {
        out += "(" + std::string(n->name);
        for (const auto v : n->values) { out += "," + std::string(v); }
        out += words(n->first) + ")";
    }
    return out;
}

} // namespace

// ---- The text ------------------------------------------------------------------------------------

TEST(scene, text_becomes_a_tree)
{
    arena a;
    const std::string_view text = "\xEF\xBB\xBF// a comment\n\none 1 2 // another\r\ntwo \"a b\" { three \"\" { }  four; // five }\n  }\n\"si\\\"x\\n\" a//b \n seven{eight}";
    const text_tree t = parse_text(text, a);
    CHECK_EQ(t.error, std::string{});
    CHECK_EQ(words(t.first), std::string("(one,1,2)(two,a b(three,)(four))(si\"x\n,a//b)(seven(eight))"));
    CHECK_EQ(t.first->line, 3);
    CHECK_EQ(t.first->next->find("four")->line, 4);
    CHECK_EQ(t.first->next->next->line, 6);
    CHECK(t.first->find("one") == nullptr);
    CHECK(parse_text("", a).ok() && parse_text("", a).first == nullptr);
}

TEST(scene, a_text_that_is_wrong_says_where)
{
    struct
    {
        const char* text;
        int line;
        const char* part;
    } const wrong[] = {
        {"a\nb\n}\n", 3, "nothing was open"},
        {"a\nb {\nc {\n}\n\n", 2, "never closed"},   // the one that is open, not the end of the file
        {"a\n{\n}\n", 2, "needs a name"},
        {"a\nb \"c\nd\"", 2, "not closed"},
        {"a \"\\q\"", 1, "after a \\"},
        {"a\nb\x01", 2, "not text"},
    };
    for (const auto& w : wrong)
    {
        arena a;
        const text_tree t = parse_text(w.text, a);
        CHECK_EQ(t.error_line, w.line);
        CHECK(t.error.find(w.part) != std::string::npos);
        CHECK(t.first == nullptr);
    }
    arena a;
    std::string deep;
    for (int i = 0; i < 100000; ++i) { deep += "a {"; }
    CHECK(parse_text(deep, a).error.find("too many") != std::string::npos);
}

TEST(scene, every_word_survives)
{
    for_random(300, [](rng& r) {
        const std::string_view letters = "ab \t\n\"\\{};/#.\xC3\xA9\r\x01";
        std::vector<std::string> want;
        text_writer w;
        w.node("top").open();
        for (int i = 0; i < 20; ++i)
        {
            std::string word;
            for (int n = r.whole(0, 6); n > 0; --n) { word += letters[static_cast<std::size_t>(r.whole(0, static_cast<int>(letters.size()) - 1))]; }
            w.node(word).word(word);
            want.push_back(std::move(word));
        }
        w.close();
        const std::string text = w.take();
        arena a;
        const text_tree t = parse_text(text, a);
        CHECK_EQ(t.error, std::string{});
        const text_node* n = t.first != nullptr ? t.first->first : nullptr;
        for (const std::string& word : want)
        {
            CHECK(n != nullptr && n->name == word && n->values.size() == 1 && n->values[0] == word);
            n = n != nullptr ? n->next : nullptr;
        }
        text_writer again;
        write_node(again, *t.first);
        CHECK_EQ(again.take(), text);
    });
}

TEST(scene, every_float_survives_and_is_short)
{
    const auto shown = [](float v, double unit = 1.0) {
        text_writer w;
        std::string s = w.node("x").number(v, unit).take();
        return s.substr(2, s.size() - 3);
    };
    CHECK_EQ(shown(0.1f), std::string("0.1"));
    CHECK_EQ(shown(-2.0f), std::string("-2"));
    CHECK_EQ(shown(-0.0f), std::string("0"));
    CHECK_EQ(shown(16777216.0f), std::string("16777216"));
    const double degree = 3.14159265358979323846 / 180.0;
    CHECK_EQ(shown(static_cast<float>(40.0 * degree), degree), std::string("40"));

    for_random(20000, [&](rng& r) {
        const float v = std::bit_cast<float>((static_cast<std::uint32_t>(r.whole(0, 65535)) << 16) | static_cast<std::uint32_t>(r.whole(0, 65535)));
        if (!std::isfinite(v)) { return; }
        double back = 0.0;
        CHECK(read_number(shown(v), back));
        CHECK_EQ(static_cast<float>(back), v);
        if (std::fabs(v) > 1.0e4f || std::fabs(v) < 1.0e-20f) { return; }
        CHECK(read_number(shown(v, degree), back));
        CHECK_EQ(static_cast<float>(back * degree), v);
    });
    double d = 0.0;
    for (const char* no : {"", "nan", "inf", "0x10", "1.0f", "1,5", "--1", "1e999", "."}) { CHECK(!read_number(no, d)); }
}

TEST(scene, a_point_is_a_point_in_every_country)
{
    // Where numbers have a comma, `printf` writes one and `strtod` wants one.
    const std::string before = std::setlocale(LC_NUMERIC, nullptr);
    for (const char* place : {"de_DE.UTF-8", "de_DE.utf8", "de-DE", "fr_FR.UTF-8", "German_Germany"})
    {
        if (std::setlocale(LC_NUMERIC, place) != nullptr) { break; }
    }
    text_writer w;
    CHECK_EQ(w.node("x").number(1.5f).take(), std::string("x 1.5\n"));
    double d = 0.0;
    CHECK(read_number("1.5", d) && d == 1.5);
    CHECK(!read_number("1,5", d));
    (void)std::setlocale(LC_NUMERIC, before.c_str());
}

// ---- The scene -----------------------------------------------------------------------------------

TEST(scene, a_file_that_somebody_typed)
{
    loaded s(R"(scene 1

// Anything may be left out.
entity "the lantern" {
    transform { position 1.5 0.6 -1.2 }
    lamp {
        kind spot
        outer_angle 40
        casts_shadow yes
    }
    entity handle {
        transform { rotation 0 90 0 }   // three angles, in degrees
        renderable { mesh cube; tint #808080 }
    }
}
entity { gadget { velocity 2; target handle; temper cross } }
)");
    CHECK(s.report.ok());
    CHECK_EQ(s.report.entities, 3);
    CHECK_EQ(s.report.components, 5);
    const ecs::entity lantern = ecs::find_named(s.world, "the lantern");
    const ecs::entity handle = ecs::find_named(s.world, "handle");
    CHECK_EQ(s.world.get<transform>(lantern)->position.z, -1.2f);
    CHECK_EQ(s.world.get<transform>(lantern)->scale.x, 1.0f);
    CHECK(s.world.has<ecs::world_transform>(lantern));
    CHECK(s.world.get<ecs::parent>(handle)->value == lantern);
    const local_light& l = *s.world.get<local_light>(lantern);
    CHECK(l.kind == local_light_kind::spot && l.casts_shadow);
    CHECK_NEAR(l.outer_angle, 0.6981317f, 1.0e-7f);
    CHECK_EQ(l.range, local_light{}.range);
    const vec3 x = rotate(s.world.get<transform>(handle)->rotation, vec3{1.0f, 0.0f, 0.0f});
    CHECK_NEAR(x.z, -1.0f, 1.0e-6f);   // +90 about y takes x to -z, as in 7.1
    CHECK(s.store.mesh_at(s.world.get<renderable>(handle)->mesh) != nullptr);
    CHECK_EQ(s.world.get<renderable>(handle)->mat.tint, 0xFF808080u);
    s.world.view<gadget>().each([&](const gadget& g) {
        CHECK_EQ(g.speed, 2.0f);   // under its old name
        CHECK(g.temper == mood::cross && g.target == handle);
    });
    CHECK_EQ(find_named(s.world, "nobody"), ecs::null_entity);
}

TEST(scene, written_and_read_and_written_it_is_the_same)
{
    for_random(60, [](rng& r) {
        loaded a;
        std::vector<ecs::entity> made;
        const auto v3 = [&] { return vec3{r.range(-9.0f, 9.0f), r.range(-1.0e-6f, 1.0e-6f), r.range(-1.0e6f, 1.0e6f)}; };
        for (int i = 0; i < 40; ++i)
        {
            const ecs::entity e = a.world.create();
            if (r.chance(0.7f)) { a.world.add(e, ecs::name{"n" + std::to_string(r.whole(0, 25))}); }   // some twice
            if (r.chance(0.8f)) { ecs::add_hierarchy_components(a.world, e, {.position = v3(), .rotation = r.rotation()}); }
            if (r.chance(0.5f)) { a.world.add(e, local_light{.kind = r.chance(0.5f) ? local_light_kind::spot : local_light_kind::point, .colour = {r.range(0.0f, 1.0f), 0.5f, 0.1f}, .outer_angle = r.range(0.1f, 1.5f)}); }
            if (r.chance(0.5f)) { a.world.add(e, renderable{.mesh = a.store.find_mesh("cube"), .mat = {.tint = static_cast<Uint32>(r.whole(0, 0x7FFFFFFE)), .mode = alpha_mode::mask}, .closed = r.chance(0.5f)}); }
            if (r.chance(0.5f)) { a.world.add(e, gadget{.on = r.chance(0.5f), .count = r.whole(-5, 5), .turn = r.range(-3.0f, 3.0f), .label = "a \"b\"\n{", .target = made.empty() ? e : made[static_cast<std::size_t>(r.whole(0, i - 1))]}); }
            if (!made.empty() && r.chance(0.6f)) { CHECK(ecs::set_parent(a.world, e, made[static_cast<std::size_t>(r.whole(0, i - 1))]) == ecs::parent_status::ok); }
            made.push_back(e);
        }
        // Numbers are used again (5.8), so the order in the registry is not that of making.
        for (int i = 0; i < 6; ++i) { (void)ecs::destroy_subtree(a.world, made[static_cast<std::size_t>(r.whole(0, 39))]); }
        a.world.view<gadget>().each([&](gadget& g) { if (!a.world.alive(g.target)) { g.target = ecs::null_entity; } });

        const std::string first = a.write();
        loaded b(first);
        for (const scene_problem& p : b.report.problems) { CHECK_EQ(p.what, std::string{}); }
        CHECK_EQ(b.world.size(), a.world.size());
        CHECK_EQ(b.write(), first);

        // And not only the text: every thing that had a unique name is what it was.
        std::map<std::string, int> count;
        a.world.view<ecs::name>().each([&](const ecs::name& n) { ++count[n.text]; });
        a.world.view<ecs::name, ecs::world_transform, transform>().each([&](ecs::entity, const ecs::name& n, const ecs::world_transform&, const transform& t) {
            if (count[n.text] != 1) { return; }
            const transform* const other = b.world.get<transform>(ecs::find_named(b.world, n.text));
            CHECK(other != nullptr && other->position.x == t.position.x && other->position.y == t.position.y && other->position.z == t.position.z);
            CHECK(other != nullptr && other->rotation.v.x == t.rotation.v.x && other->rotation.w == t.rotation.w);
        });
    });
}

TEST(scene, no_member_is_forgotten)
{
    // Every field is so many bytes at such a place. What none of them covers must be the gaps
    // that the compiler left. Has this failed because you gave a component another member? Then
    // describe it in `add_engine_components`, or it will not be saved.
    const std::map<std::string_view, std::size_t> gaps = {{"renderable", 3}, {"lamp", 3}, {"active_camera", 1}};
    component_types ours;
    add_engine_components(ours);
    for (const component_type& t : ours.all())
    {
        std::vector<int> covered(t.size, 0);
        for (const field_type& f : t.fields)
        {
            const std::size_t from = static_cast<std::size_t>(static_cast<const char*>(f.in(t.fresh)) - static_cast<const char*>(t.fresh));
            for (std::size_t i = 0; i < f.size; ++i) { ++covered[from + i]; }
        }
        const auto bare = static_cast<std::size_t>(std::count(covered.begin(), covered.end(), 0));
        CHECK(std::all_of(covered.begin(), covered.end(), [](int n) { return n < 2; }));   // nothing twice
        const auto it = gaps.find(t.name);
        if (bare != (it != gaps.end() ? it->second : 0)) { CHECK_EQ(std::string(t.name) + " " + std::to_string(bare), std::string{}); }
    }
}

TEST(scene, a_model_is_named_and_not_copied)
{
    loaded a;
    const model_load lantern = a.store.load_model("lantern.glb");
    const ecs::entity one = spawn_model(a.world, a.store, lantern, {.position = {1.0f, 0.0f, 0.0f}});
    a.world.add(one, ecs::name{"one"});
    (void)spawn_model(a.world, a.store, lantern);
    const std::string text = a.write();
    CHECK_EQ(text, std::string("scene 1\n\nentity one {\n    transform {\n        position 1 0 0\n    }\n    model {\n        file lantern.glb\n    }\n}\n\n"
                               "entity {\n    transform\n    model {\n        file lantern.glb\n    }\n}\n"));
    loaded b(text);
    CHECK(b.report.ok());
    CHECK_EQ(b.world.size(), a.world.size());   // the parts are there again
    std::size_t drawn = 0;
    b.world.view<renderable, generated>().each([&](const renderable& r, const generated&) { drawn += b.store.mesh_at(r.mesh) != nullptr && r.mat.textured() ? 1u : 0u; });
    CHECK_EQ(drawn, 2 * lantern.meshes.size());
}

TEST(scene, a_part_of_a_model_brings_the_model)
{
    // Somebody took a mesh and a picture out of a model. The names lead back to the file.
    loaded s("scene 1\nentity { renderable { mesh lantern.glb#0; albedo_map lantern.glb:image0 } }\n");
    for (const scene_problem& p : s.report.problems) { CHECK_EQ(p.what, std::string{}); }
    CHECK_EQ(s.write(), std::string("scene 1\n\nentity {\n    renderable {\n        mesh lantern.glb#0\n        albedo_map lantern.glb:image0\n    }\n}\n"));
}

TEST(scene, what_is_wrong_is_said_with_its_line)
{
    loaded s(
        "scene 1\n"
        "entity a {\n"
        "    transfrom {\n"                 // 3
        "        position 1 2 3\n"
        "    }\n"
        "    transform {\n"
        "        postion 1 2 3\n"           // 7
        "        position 1 2\n"            // 8
        "        scale 1 2 x\n"             // 9
        "        rotation 0 0 0 0\n"        // 10
        "    }\n"
        "    transform\n"                   // 12
        "    lamp { kind bulb; casts_shadow maybe }\n"   // 13, twice
        "    renderable { mesh cub; tint red }\n"        // 14, twice
        "    gadget { count 1.5; target b }\n"           // 15, and 17 for a target nobody is
        "}\n"
        "entity { gadget { target a } }\n"  // fine
        "entity { gadget { target nobody } }\n"
        "light\n");
    std::map<int, int> lines;
    for (const scene_problem& p : s.report.problems) { ++lines[p.line]; }
    const std::map<int, int> want = {{3, 1}, {7, 1}, {8, 1}, {9, 1}, {10, 1}, {12, 1}, {13, 2}, {14, 2}, {15, 2}, {18, 1}, {19, 1}};
    CHECK(lines == want);
    CHECK(s.report.problems[0].what.find("did you mean 'transform'?") != std::string::npos);
    CHECK(s.report.problems[1].what.find("did you mean 'position'?") != std::string::npos);
    CHECK_EQ(s.report.entities, 3);   // and the rest is there

    for (const char* text : {"", "entity a\n", "scene 2\nentity a\n", "scene\n", "scene 1\nentity a {\n"})
    {
        loaded nothing(text);
        CHECK_EQ(nothing.report.problems.size(), std::size_t{1});
        CHECK_EQ(nothing.world.size(), std::size_t{0});
    }
}

TEST(scene, the_level_we_ship_is_as_we_would_write_it)
{
    // So that opening it in the editor and saving it changes nothing that nobody changed. (This
    // program has no `spin`. It keeps those.)
    std::ifstream file("assets/world.scene", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CHECK(!text.empty());
    loaded s;
    (void)s.store.insert_mesh("torus", make_torus(8, 4, 0.5f, 0.1f));
    (void)s.store.insert_mesh("pane", with_normals(quad_mesh(), normal_style::flat));
    s.report = read_scene(text, s.world, s.store, k_types);
    for (const scene_problem& p : s.report.problems) { CHECK(p.what.find("'spin'") != std::string::npos); }
    // An unknown component comes after the known ones, and in our file `spin` stands last anyway.
    CHECK_EQ(s.write(), text);
}

TEST(scene, what_this_program_does_not_know_it_keeps)
{
    const std::string text = "scene 1\n\nentity door {\n    transform\n    hinge {\n        at 1 \"2 3\"\n        limits {\n            low -10\n        }\n    }\n    entity\n}\n";
    loaded s(text);
    CHECK_EQ(s.report.problems.size(), std::size_t{1});
    CHECK_EQ(s.write(), text);
}

TEST(scene, what_is_not_written_is_said)
{
    const auto problems = [](loaded& s) {
        scene_report r;
        (void)write_scene(s.world, s.store, k_types, r);
        std::string all;
        for (const scene_problem& p : r.problems) { all += p.what + "\n"; }
        return all;
    };
    {
        loaded s;
        s.world.add(s.world.create(), forgotten{});
        CHECK(problems(s).find("forgotten") != std::string::npos);   // the compiler's name for it
    }
    {
        // Two that hang on each other: `set_parent` would refuse, `add` does not.
        loaded s;
        const ecs::entity a = s.world.create();
        const ecs::entity b = s.world.create();
        s.world.add(a, ecs::parent{b});
        s.world.add(b, ecs::parent{a});
        CHECK(problems(s).find("2 entities") != std::string::npos);
    }
    {
        // Something of ours on something that is made again.
        loaded s;
        const ecs::entity part = s.world.create();
        s.world.add(part, generated{});
        s.world.add(s.world.create(), ecs::parent{part});
        s.world.add(s.world.create(), gadget{.target = part});
        CHECK(problems(s).find("1 entities") != std::string::npos);
        CHECK(problems(s).find("gadget.target") != std::string::npos);
    }
    {
        loaded s;
        s.world.add(s.world.create(), transform{.position = {std::nanf(""), 0.0f, 0.0f}});
        s.world.add(s.world.create(), renderable{.mesh = mesh_handle{12345}});
        CHECK(problems(s).find("transform.position is not a number") != std::string::npos);
        CHECK(problems(s).find("renderable.mesh is a mesh without a name") != std::string::npos);
    }
}

TEST(scene, no_file_brings_it_down)
{
    loaded good;
    const ecs::entity a = good.world.create();
    good.world.add(a, ecs::name{"a \"name\""});
    ecs::add_hierarchy_components(good.world, a, {.position = {1.5f, 0.1f, 1.0e-9f}});
    good.world.add(a, local_light{.kind = local_light_kind::spot, .casts_shadow = true});
    const ecs::entity b = good.world.create();
    (void)ecs::set_parent(good.world, b, a);
    good.world.add(b, gadget{.on = true, .label = "x\ty", .target = a});
    good.world.add(b, renderable{.mesh = good.store.find_mesh("cube"), .mat = {.tint = 0x80123456u}});
    const std::string text = good.write();

    for_random(3000, [&](rng& r) {
        std::string bad = text;
        for (int n = r.whole(1, 8); n > 0; --n)
        {
            const std::size_t at = static_cast<std::size_t>(r.whole(0, static_cast<int>(bad.size()) - 1));
            const std::size_t len = std::min(bad.size() - at, static_cast<std::size_t>(r.whole(1, 30)));
            switch (r.whole(0, 3))
            {
            case 0:  bad[at] = static_cast<char>(r.whole(0, 255)); break;
            case 1:  bad.erase(at, len); break;
            case 2:  bad.insert(at, bad.substr(static_cast<std::size_t>(r.whole(0, static_cast<int>(bad.size()) - 1)), len)); break;
            default: bad[at] = "{}\"\\\n #;"[r.whole(0, 7)]; break;
            }
            if (bad.empty()) { bad = " "; }
        }
        loaded s(bad);
        // Whatever it made of that, it is a world, and one that can be written and read.
        scene_report quiet;
        const std::string once = write_scene(s.world, s.store, k_types, quiet);
        loaded t(once);
        CHECK_EQ(write_scene(t.world, t.store, k_types, quiet), once);
    });
}

TEST(scene, saving_does_not_risk_the_old_file)
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / test::only_ours("engine_tests") / "scenes";
    fs::create_directories(dir);
    loaded s("scene 1\nentity a\n");
    s.store.paths().add_root(dir.string());
    const std::string path = (dir / "level.scene").string();
    CHECK(save_scene(path.c_str(), s.world, s.store, k_types));
    s.world.add(s.world.create(), ecs::name{"b"});
    CHECK(save_scene(path.c_str(), s.world, s.store, k_types));   // over the old one
    loaded t;
    t.store.paths().add_root(dir.string());
    CHECK(load_scene("level.scene", t.world, t.store, k_types).ok());
    CHECK_EQ(t.world.size(), std::size_t{2});

#ifndef _WIN32
    // The disk is full: here, no file may be longer than fifty bytes. `SDL_SaveFile` (3.4.12) says
    // that it has saved, because the failure comes when a buffer is emptied (9.8). A short text
    // fails there and a long one before, so both.
    for (const int things : {2, 100})
    {
        rlimit before{};
        (void)getrlimit(RLIMIT_FSIZE, &before);
        const rlimit little{50, before.rlim_max};
        const auto handler = std::signal(SIGXFSZ, SIG_IGN);
        loaded more;
        for (int i = 0; i < things; ++i) { ecs::add_hierarchy_components(more.world, more.world.create(), {}); }
        (void)setrlimit(RLIMIT_FSIZE, &little);
        const bool saved = save_scene(path.c_str(), more.world, more.store, k_types);
        (void)setrlimit(RLIMIT_FSIZE, &before);
        (void)std::signal(SIGXFSZ, handler);
        CHECK(!saved);
        CHECK(!fs::exists(path + ".new"));
        loaded old;
        old.store.paths().add_root(dir.string());
        CHECK(load_scene("level.scene", old.world, old.store, k_types).ok());
        CHECK_EQ(old.world.size(), std::size_t{2});
    }
#endif

    // Something is in the way of the new file. The old one must still be whole.
    fs::create_directories(path + ".new");
    s.world.clear();
    CHECK(!save_scene(path.c_str(), s.world, s.store, k_types));
    loaded u;
    u.store.paths().add_root(dir.string());
    CHECK(load_scene("level.scene", u.world, u.store, k_types).ok());
    CHECK_EQ(u.world.size(), std::size_t{2});
    CHECK(!load_scene("no such.scene", u.world, u.store, k_types).ok());
    std::error_code ignored;
    fs::remove_all(dir, ignored);
}
