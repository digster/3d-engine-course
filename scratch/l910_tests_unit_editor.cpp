// tests/unit/editor.cpp — Lesson 9.10.
//
// An editor is where people's work can be lost, so its logic is tested without a window, and then
// a monkey is given the mouse and the keyboard.
#include "check.hpp"

#include <engine/asset/asset_store.hpp>
#include <engine/ecs/hierarchy.hpp>
#include <engine/ecs/name.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/renderable.hpp>
#include <engine/scene/scene_file.hpp>
#include <engine/ui/edit_session.hpp>
#include <engine/ui/world_editor.hpp>

#include <imgui.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

using namespace engine;
using test::for_random;
using test::rng;

namespace {

/// Somebody opens a door. A field that refers to another entity.
struct opens
{
    ecs::entity door{};
    float angle = 1.5f;
};

struct desk
{
    ecs::registry world;
    asset_store store{search_path{}};
    component_types types;
    edit_session session{world, store, types};
    scene_report report;

    explicit desk(std::string_view text = "scene 1\n\nentity table {\n    transform {\n        position 1 0 0\n        scale 2 2 2\n    }\n    entity cup {\n        transform {\n            position 0 1 0\n        }\n    }\n}\n\nentity lamp {\n    transform\n    lamp\n}\n")
    {
        store.paths().add_root("assets");
        (void)store.insert_mesh("cube", with_normals(cube_mesh(), normal_style::flat));
        add_engine_components(types);
        types.add<opens>("opens", {field<&opens::door>("door"), angle_field<&opens::angle>("angle")});
        report = read_scene(text, world, store, types);
        session.begin(report.problems);
    }
    std::string text()
    {
        scene_report r;
        return write_scene(world, store, types, r);
    }
    ecs::entity find(const char* name) { return ecs::find_named(world, name); }
    vec3 place(const char* name)
    {
        ecs::hierarchy tree;
        (void)tree.rebuild_and_resolve(world);
        return translation_of(world.get<ecs::world_transform>(find(name))->matrix);
    }
};

/// One of them, whichever.
ecs::entity anybody(const ecs::registry& world, rng& r)
{
    std::vector<ecs::entity> all;
    for (std::uint32_t i = 0; i < world.entities().slot_count(); ++i)
    {
        const ecs::entity e = ecs::make_entity(i, world.entities().generation_of(i));
        if (world.alive(e)) { all.push_back(e); }
    }
    return all.empty() ? ecs::null_entity : all[static_cast<std::size_t>(r.whole(0, static_cast<int>(all.size()) - 1))];
}

} // namespace

TEST(editor, whatever_is_done_can_be_undone)
{
    for_random(40, [](rng& r) {
        desk d;
        int restored = 0;
        d.session.on_new_world = [&] { ++restored; };
        std::vector<std::string> history{d.text()};
        for (int i = 0; i < 40; ++i)
        {
            const ecs::entity e = anybody(d.world, r);
            switch (r.whole(0, 7))
            {
            case 0: (void)d.session.create(r.chance(0.5f) ? e : ecs::null_entity); break;
            case 1:
                if (r.chance(0.4f)) { d.session.remove(e); }
                break;
            case 2: (void)d.session.duplicate(e); break;
            case 3: (void)d.session.hang(e, r.chance(0.7f) ? anybody(d.world, r) : ecs::null_entity); break;
            case 4:
                if (e.valid()) { d.session.add_component(e, d.types.all()[static_cast<std::size_t>(r.whole(0, static_cast<int>(d.types.all().size()) - 1))]); }
                break;
            case 5:
                if (e.valid()) { d.session.remove_component(e, d.types.all()[static_cast<std::size_t>(r.whole(0, static_cast<int>(d.types.all().size()) - 1))]); }
                break;
            case 6:
                if (local_light* const l = d.world.get<local_light>(e))
                {
                    l->intensity = r.range(0.0f, 50.0f);
                    d.session.commit("lamp.intensity");
                }
                break;
            default: d.session.commit("nothing at all"); break;   // is no step
            }
            if (std::string now = d.text(); now != history.back()) { history.push_back(std::move(now)); }
        }
        // All the way back, and all the way forth again.
        for (std::size_t k = history.size() - 1; k-- > 0;)
        {
            CHECK(d.session.can_undo());
            d.session.undo();
            CHECK_EQ(d.text(), history[k]);
        }
        CHECK(!d.session.can_undo());
        CHECK(!d.session.unsaved());
        for (std::size_t k = 1; k < history.size(); ++k)
        {
            d.session.redo();
            CHECK_EQ(d.text(), history[k]);
        }
        CHECK(!d.session.can_redo());
        CHECK_EQ(static_cast<std::size_t>(restored), 2 * (history.size() - 1));
    });
}

TEST(editor, a_step_brings_back_what_was_selected)
{
    desk d;
    d.session.select(d.find("cup"));
    d.world.get<transform>(d.session.selected())->position.y = 5.0f;
    d.session.commit("transform.position");
    CHECK_EQ(std::string(d.session.undo_name()), std::string("transform.position"));
    d.session.remove(d.find("lamp"));
    CHECK(!d.session.selected().valid());
    d.session.undo();
    CHECK(d.find("lamp").valid());
    CHECK(!d.session.selected().valid() || d.session.selected() == d.find("cup"));
    d.session.undo();
    CHECK(d.session.selected() == d.find("cup"));   // another number, and the same cup
    CHECK_EQ(d.world.get<transform>(d.session.selected())->position.y, 1.0f);
    // Something else is done instead: what was undone is gone, for both directions.
    const std::string here = d.text();
    (void)d.session.create();
    CHECK(!d.session.can_redo());
    d.session.undo();
    CHECK_EQ(d.text(), here);
    CHECK(!d.session.can_undo());
}

TEST(editor, hanging_something_elsewhere_leaves_it_where_it_is)
{
    desk d;
    const vec3 before = d.place("cup");
    CHECK_NEAR(before, (vec3{1.0f, 2.0f, 0.0f}), 1.0e-6);
    CHECK(d.session.hang(d.find("cup"), d.find("lamp")));
    CHECK_NEAR(d.place("cup"), before, 1.0e-6);
    CHECK_NEAR(d.world.get<transform>(d.find("cup"))->scale.x, 2.0f, 1.0e-6);   // the table's, and now its own
    CHECK(d.session.hang(d.find("cup"), ecs::null_entity));
    CHECK_NEAR(d.place("cup"), before, 1.0e-6);
    CHECK(d.session.hang(d.find("table"), d.find("cup")));
    CHECK(!d.session.hang(d.find("cup"), d.find("table")));   // round in a circle
    CHECK(!d.session.hang(d.find("cup"), d.find("cup")));
}

TEST(editor, a_copy_is_a_thing_of_its_own)
{
    desk d("scene 1\nentity door { transform }\nentity switch {\n    opens { door door; angle 90 }\n    entity knob { transform }\n}\n");
    CHECK(d.report.ok());
    const ecs::entity copy = d.session.duplicate(d.find("switch"));
    CHECK(copy.valid() && copy == d.find("switch 2") && copy == d.session.selected());
    CHECK(d.world.get<opens>(copy)->door == d.find("door"));   // the same door, which is not in the copy
    CHECK_EQ(d.world.size(), std::size_t{5});
    const ecs::entity third = d.session.duplicate(copy);
    CHECK(third.valid() && third == d.find("switch 3"));       // and not "switch 2 2"

    // Through the clipboard into another level, where there is no such door.
    const std::string text = d.session.copy(copy);
    CHECK(text.starts_with("scene 1\n\nentity \"switch 2\" {"));
    desk other;
    const ecs::entity there = other.session.paste(text, other.find("table"));
    CHECK(there.valid() && other.world.get<ecs::parent>(there)->value == other.find("table"));
    CHECK(!other.world.get<opens>(there)->door.valid());
    CHECK(!other.session.paste("a letter to my aunt").valid());
}

TEST(editor, playing_changes_nothing)
{
    desk d;
    const std::string before = d.text();
    d.session.play();
    CHECK(d.session.playing() && !d.session.can_undo());
    d.world.get<transform>(d.find("cup"))->position = {9.0f, 9.0f, 9.0f};
    (void)d.world.destroy(d.find("lamp"));
    d.session.commit("not now");
    CHECK(!d.session.unsaved());
    d.session.stop();
    CHECK_EQ(d.text(), before);
    CHECK(!d.session.can_undo());
}

TEST(editor, saving_while_it_plays_saves_the_level)
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / test::only_ours("engine_tests_editor");
    fs::create_directories(dir);
    const std::string file = (dir / "level.scene").string();
    const auto content = [&] {
        std::ifstream f(file, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    };
    desk d("scene 1\nentity a { transform; what is this }\n");
    CHECK_EQ(d.session.problems().size(), std::size_t{1});
    (void)d.session.create();
    CHECK(d.session.unsaved());
    const std::string level = d.text();
    d.session.play();
    d.world.get<transform>(d.find("a"))->position.x = 7.0f;
    CHECK(d.session.save(file.c_str()));
    CHECK_EQ(content(), level);
    CHECK(d.session.is_saved(content()) && !d.session.unsaved() && d.session.problems().empty());
    d.session.stop();
    d.session.undo();
    CHECK(d.session.unsaved());   // back before what is in the file
    CHECK(!d.session.save((dir / "no such place" / "x.scene").string().c_str()));
    CHECK(d.session.unsaved());
    std::error_code ignored;
    fs::remove_all(dir, ignored);
}

TEST(editor, a_model_brings_its_parts_and_takes_them_away)
{
    desk d;
    const ecs::entity e = d.session.create();
    const component_type& model = *d.types.find("model");
    d.session.add_component(e, model);
    const std::size_t bare = d.world.size();
    d.world.get<model_instance>(e)->file = "shapes.glb";
    d.session.model_changed(e);
    d.session.commit("model.file");
    CHECK(d.world.size() > bare);
    d.world.get<model_instance>(e)->file = "lantern.glb";
    d.session.model_changed(e);
    d.session.commit("model.file");
    CHECK_EQ(d.world.size(), bare + 1);
    // The part is somebody else's. Nothing hangs on it, and nobody takes it away.
    ecs::entity part;
    d.world.view<generated>().each([&](ecs::entity g, const generated&) { part = g; });
    CHECK(!d.session.hang(d.find("cup"), part) && !d.session.hang(part, d.find("cup")));
    d.session.remove(part);
    CHECK(d.world.alive(part));
    d.session.remove_component(e, model);
    CHECK_EQ(d.world.size(), bare);
    for (int i = 0; i < 4; ++i) { d.session.undo(); }
    CHECK_EQ(d.world.size(), std::size_t{4});
}

TEST(editor, a_monkey_does_no_harm)
{
    // No window and no card: ImGui only needs to be told how large the screen is, and what the
    // hands do. The monkey prefers the panels, because it is there that something can go wrong.
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1000.0f, 700.0f};
    unsigned char* pixels = nullptr;
    int w = 0;
    int h = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
    std::string clipboard;   // its own, and not that of whoever runs the tests
    ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
    platform.Platform_ClipboardUserData = &clipboard;
    platform.Platform_GetClipboardTextFn = [](ImGuiContext*) { return static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)->c_str(); };
    platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* t) { *static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData) = t; };

    const std::string file = (std::filesystem::temp_directory_path() / test::only_ours("engine_tests_monkey")).string();
    std::set<std::string> done;
    const std::string start = desk().text();
    for_random(6, [&](rng& r) {
        desk d;
        world_editor editor(d.world, d.store, d.types, d.session);
        ImVec2 mouse{100.0f, 100.0f};
        int button = 0;
        int held = 0;
        for (int frame = 0; frame < 20000; ++frame)
        {
            io.DeltaTime = 1.0f / 60.0f;
            // It goes somewhere, presses, holds for a while and perhaps pulls, and lets go.
            if (held > 0)
            {
                if (r.chance(0.5f)) { io.AddMousePosEvent(mouse.x += r.range(-20.0f, 20.0f), mouse.y += r.range(-4.0f, 4.0f)); }
                if (--held == 0) { io.AddMouseButtonEvent(button, false); }
            }
            else if (r.chance(0.4f))
            {
                mouse = r.chance(0.4f) ? ImVec2{r.range(10.0f, 290.0f), r.range(30.0f, 200.0f)} : ImVec2{r.range(650.0f, 990.0f), r.range(30.0f, 690.0f)};
                io.AddMousePosEvent(mouse.x, mouse.y);
            }
            else if (r.chance(0.5f))
            {
                button = r.chance(0.9f) ? 0 : 1;
                held = r.chance(0.7f) ? 1 : r.whole(2, 12);
                io.AddMouseButtonEvent(button, true);
            }
            if (r.chance(0.05f))
            {
                const ImGuiKey keys[] = {ImGuiKey_Z, ImGuiKey_Y, ImGuiKey_D, ImGuiKey_V, ImGuiKey_Delete, ImGuiKey_Enter, ImGuiKey_Escape};
                const ImGuiKey key = keys[r.whole(0, 6)];
                io.AddKeyEvent(ImGuiMod_Ctrl, r.chance(0.7f));
                io.AddKeyEvent(key, true);
                io.AddKeyEvent(key, false);
                io.AddKeyEvent(ImGuiMod_Ctrl, false);
            }
            if (r.chance(0.05f)) { io.AddInputCharacter(static_cast<unsigned>(r.whole(32, 126))); }
            if (r.chance(0.01f)) { clipboard = d.session.copy(d.session.selected()); }
            if (frame % 60 == 0)   // somebody helps it now and then, or it plays most of the time and has nothing in its hand
            {
                d.session.stop();
                if (!d.session.selected().valid()) { d.session.select(anybody(d.world, r)); }
            }
            ImGui::NewFrame();
            if (frame % 20 == 0)   // it drags them away and folds them, and then there is nothing left to do
            {
                ImGui::SetWindowPos("World", {10.0f, 10.0f});
                ImGui::SetWindowPos("Thing", {650.0f, 10.0f});
                ImGui::SetWindowSize("World", {280.0f, 680.0f});
                ImGui::SetWindowSize("Thing", {340.0f, 680.0f});
                ImGui::SetWindowCollapsed("World", false);
                ImGui::SetWindowCollapsed("Thing", false);
            }
            editor.draw(file);
            ImGui::Render();
            done.insert(std::string(d.session.undo_name()));
            if (d.world.size() > 60 || d.world.empty())
            {
                d.world.clear();
                (void)read_scene(start, d.world, d.store, d.types);
                d.session.begin();
            }
        }
        io.ClearInputKeys();
        io.AddMouseButtonEvent(0, false);
        io.AddMouseButtonEvent(1, false);
        d.session.stop();

        // Whatever is left is a level like any other.
        const std::string text = d.text();
        desk again(text);
        for (const scene_problem& p : again.report.problems) { CHECK_EQ(p.what, std::string{}); }
        CHECK_EQ(again.text(), text);
    });
    ImGui::DestroyContext();
    CHECK(done.size() > 12);   // it has done something, and not always the same
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
}
