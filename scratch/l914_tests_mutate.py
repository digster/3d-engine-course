#!/usr/bin/env python3
"""tests/mutate.py — break the engine on purpose, and see whether the tests notice.

    python3 tests/mutate.py                      # every mutant, in build/
    python3 tests/mutate.py --only raster        # those whose file has "raster" in it
    python3 tests/mutate.py --groups math phys   # with only some of the tests
    python3 tests/mutate.py --gpu                # the renderer's, which need a graphics card (9.5)

Lesson 9.2. Coverage says which lines the tests RAN. This says which lines they would
MISS: each mutant below is one small change of the kind a person makes, the tests are
built against it, and a mutant that survives is a bug nothing would have caught.

HOW IT IS FAST ENOUGH TO USE. Nothing is rebuilt but the one file with the bug in it. Its
object goes on the linker's command line before libengine.a, so its functions are the ones
that get used and the library's copy is never pulled in. A mutant in a HEADER is compiled
into the tests instead: the changed header is put in a directory that is searched first.

The exit code is the number of survivors not marked `known`. A known survivor needs a
reason, written beside it.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INC, SRC = "engine/include/engine/", "engine/src/"

# (file, the text as it is, the text with the bug, what the bug is, why it is known to survive)
MUTANTS = [
    # ---- mathematics
    (INC + "math/quat.hpp", "b.v * a.w + a.v * b.w + cross(a.v, b.v)", "b.v * a.w + a.v * b.w + cross(b.v, a.v)", "quaternions multiplied in the wrong order", ""),
    (INC + "math/quat.hpp", "default: return {d10 * scale, {s02 * scale, s21 * scale", "default: return {d10 * scale, {s21 * scale, s02 * scale", "two terms swapped in the rarest branch of matrix to quaternion", ""),
    (INC + "math/quat.hpp", "quat_pow_unit(conjugate(a) * nearest(a, b), t)", "quat_pow_unit(conjugate(a) * b, t)", "slerp goes the long way round", ""),
    (INC + "math/mat4.hpp", "return transpose(inverse(linear_of(model)));", "return linear_of(model);", "a normal transformed like a point", ""),
    (INC + "math/mat4.hpp", "const vec3 backward = normalised(eye - target);", "const vec3 backward = normalised(target - eye);", "the camera looks away from its target", ""),
    (INC + "math/mat4.hpp", "const float B = far_z * near_z / range;", "const float B = 2.0f * far_z * near_z / range;", "OpenGL's depth range", ""),
    (INC + "math/transform.hpp", "basis.c1 * t.scale.y,", "basis.c1 * t.scale.x,", "a height scaled by the width", ""),
    # ---- the rasterizer
    (INC + "gfx/raster.hpp", "return (dy == 0 && dx > 0) || (dy < 0);", "return (dy == 0 && dx > 0) || (dy <= 0);", "the bottom edge counts as a top edge", ""),
    (INC + "gfx/raster.hpp", "return (dy == 0 && dx > 0) || (dy < 0);", "return (dy == 0 && dx < 0) || (dy < 0);", "the top edge counts as a bottom edge", ""),
    (SRC + "gfx/raster.cpp", "s.bias1 = is_top_left(x2, y2, x0, y0) ? 0 : -1;", "s.bias1 = 0;", "one edge of three forgets the fill rule", ""),
    (SRC + "gfx/raster.cpp", "s.max_x = std::min(fb.width() - 1,", "s.max_x = std::min(fb.width() - 2,", "the last column is never drawn", ""),
    (SRC + "gfx/raster.cpp", "if (!(z < zrow[x])) { return false; }\n        zrow[x] = z;", "if (!(z < zrow[x])) { return false; }", "depth is tested and not written", ""),
    (SRC + "gfx/raster.cpp", "const float uu = (f0 * pu0 + f1 * pu1 + f2 * pu2) * w_recip;\n            const float vv", "const float uu = (f0 * v0.u + f1 * v1.u + f2 * v2.u);\n            const float vv", "one texture coordinate without perspective", ""),
    (INC + "gfx/clip.hpp", "return da / (da - db);", "return db / (db - da);", "the crossing measured from the wrong end", ""),
    (SRC + "gfx/clip.cpp", "if (d_cur >= 0.0f) { emit(cur); }", "if (d_cur > 0.0f) { emit(cur); }", "a corner exactly on the near plane is dropped", ""),
    (SRC + "gfx/colour.cpp", "if (encoded <= 0.04045f)", "if (encoded <= 0.4045f)", "the straight part of the sRGB curve is ten times too long", ""),
    (SRC + "gfx/mipmap.cpp", "a *= 0.25f;", "a *= 0.5f;", "mipmap alpha twice what it should be", ""),
    # ---- core
    (INC + "core/pool.hpp", "std::uint32_t next = slots_[slot_index].generation + 1u;", "std::uint32_t next = slots_[slot_index].generation;", "a stale handle finds the slot's new owner", ""),
    (INC + "core/pool.hpp", "            slots_[owners_[dead]].dense = dead;\n", "", "the item moved into the hole is lost", ""),
    (SRC + "core/fixed_step.cpp", "    accumulator_ -= h_;\n    ++steps_;", "    accumulator_ = 0.0f;\n    ++steps_;", "the time left over after a step is thrown away", ""),
    (SRC + "core/fixed_step.cpp", "            dropped_ += h_;\n", "", "dropped time is not reported", ""),
    (INC + "ecs/registry.hpp", "if (p) { p->erase(e); }", "(void)p;", "destroying an entity leaves its components behind", ""),
    (INC + "ecs/hierarchy.hpp", "if (cur == maybe_ancestor) { return true; }", "if (cur == maybe_ancestor && cur != e) { return true; }", "an entity may be its own parent", ""),
    # ---- physics
    (INC + "phys/broadphase.hpp", "return static_cast<std::int32_t>(std::floor(x / cell_size));", "return static_cast<std::int32_t>(x / cell_size);", "cells round toward zero, so two meet at the origin",
     "the answer is the same: two cells become one, which is slower and never wrong"),
    (SRC + "phys/broadphase.cpp", "ea.cy != owner_cell(ra.lo[1], rb.lo[1]) ||", "", "a pair is reported once per row it spans", ""),
    (SRC + "phys/collide.cpp", "const float overlap = r - std::fabs(centre_gap);", "const float overlap = r - centre_gap;", "a separation on the negative side is missed", ""),
    (SRC + "phys/collide.cpp", "    for (int i = 0; i < 3; ++i)\n    {\n        for (int j = 0; j < 3; ++j)\n        {\n            const vec3 c = cross(", "    for (int i = 0; i < 2; ++i)\n    {\n        for (int j = 0; j < 3; ++j)\n        {\n            const vec3 c = cross(", "three of the nine edge pairs are never tried", ""),
    (SRC + "phys/raycast.cpp", "if (u == 0.0f || v == 0.0f || w == 0.0f)\n    {", "if (u == 1.0e9f)\n    {", "a ray through an edge is not asked again in double", ""),
    (SRC + "phys/solver.cpp", "const float total = std::max(0.0f, c.normal_impulse + delta);", "const float total = c.normal_impulse + std::max(0.0f, delta);", "the increment is clamped, not the sum", ""),
    (SRC + "phys/solver.cpp", "std::max(0.0f, -c.separation - cfg.penetration_slop)", "std::max(0.0f, -c.separation + cfg.penetration_slop)", "contacts are pushed apart by the slop", ""),
    (SRC + "phys/solver.cpp", "const float limit = batch.material.friction * c.normal_impulse;", "const float limit = 0.0f;", "nothing has any friction", ""),
    (SRC + "phys/solver.cpp", "batch.restitution_used = (arrival < -cfg.restitution_threshold) ? material.restitution : 0.0f;", "batch.restitution_used = material.restitution;", "a resting crate keeps bouncing", ""),
    (SRC + "phys/rigid_body.cpp", "b.angular_velocity += world_inv_inertia(b) * cross(arm, newton_seconds);", "b.angular_velocity += world_inv_inertia(b) * cross(newton_seconds, arm);", "a push off centre turns the body the wrong way", ""),
    # ---- loaders
    (SRC + "gfx/gltf.cpp", "make_normals ? ceiling / 3 : triangles + 1", "triangles + 1", "6.19's silent bug: the ceiling checked before the vertices multiply", ""),
    (SRC + "gfx/gltf.cpp", "if (implements_extension(data->extensions_required[i])) { continue; }", "continue;", "a file we cannot read is read", ""),
    (SRC + "gfx/gltf.cpp", "desc.emissive_factor = {m.emissive_factor[0] * strength, m.emissive_factor[1] * strength,", "desc.emissive_factor = {m.emissive_factor[0] * strength, m.emissive_factor[1],", "the emissive strength misses a channel", ""),
    (SRC + "gfx/gltf.cpp", "d.uri.resize(cgltf_decode_uri(d.uri.data()));", "", "%20 stays %20", ""),
    # ---- audio
    (SRC + "audio/spatial.cpp", "return {std::cos(theta), std::sin(theta)};", "return {std::sin(theta), std::cos(theta)};", "left and right exchanged", ""),
    (SRC + "audio/spatial.cpp", "return std::max(0.0f, (g - g_max) / span);", "return std::max(0.0f, g - g_max);", "a sound at arm's length is quieter than it should be", ""),
    (SRC + "audio/mixer.cpp", "return start(s, p, stereo_gain{at.left * p.gain, at.right * p.gain});", "return start(s, p, stereo_gain{at.left, at.right});", "a spatial voice ignores the gain it was given", ""),
    # ---- two threads (9.3)
    (SRC + "audio/mixer.cpp", "while (mixes.load(std::memory_order_acquire) == now) { std::this_thread::yield(); }", "", "stop_sound returns while somebody is reading", ""),
    (SRC + "audio/mixer.cpp", "ended[slot].store(ch.generation, std::memory_order_release);", "", "a voice that has ended keeps its slot", ""),
    (INC + "core/spsc_queue.hpp", "if (tail - head_seen_ == ring_.size()) { return false; }", "", "a full queue takes one more", ""),
    (SRC + "core/jobs.cpp", "    st_->done.wait(hold, [&] { return l.inside == 0; });\n", "", "a loop returns while somebody is still in it", ""),
    (SRC + "core/jobs.cpp", "while (ours != nullptr && ours->group != &group)", "while (false)", "waiting for one job starts another", ""),
    (SRC + "gfx/soft_renderer.cpp", "row + k_band_rows - 1,", "row + k_band_rows,", "every band draws a row of the next", ""),
    # ---- the picture's last steps, and what decides what is in it
    (SRC + "gfx/frustum.cpp", "signed_distance(pl, positive_vertex(box, pl.normal)) < 0.0f", "signed_distance(pl, negative_vertex(box, pl.normal)) < 0.0f", "a box half off the screen is culled", ""),
    (SRC + "gfx/frustum.cpp", "f.planes[frustum::k_near_z] = {vec3{r2.x, r2.y, r2.z}, r2.w};", "f.planes[frustum::k_near_z] = combine(r3, r2, 1.0f);", "OpenGL's near plane", ""),
    (SRC + "gfx/hdr.cpp", "return x / (1.0f + x);\n\n    case tonemap::reinhard_white:", "return x / (1.0f - x);\n\n    case tonemap::reinhard_white:", "a tone curve with a hole in it", ""),
    (SRC + "gfx/draw_order.cpp", "return a.depth > b.depth;", "return a.depth < b.depth;", "glass drawn front to back", ""),
    (SRC + "anim/skeleton.cpp", ": model_from_joint[p] * m;", ": m * model_from_joint[p];", "a hand turned before the arm it hangs from", ""),
    (SRC + "anim/skin.cpp", "sum = sum + blend_point(palette[inf.joints[k]], v, inf.weights[k]);", "sum = sum + blend_point(palette[inf.joints[0]], v, inf.weights[k]);", "every weight goes to the first joint", ""),
    (SRC + "gfx/bloom.cpp", "if (luma >= threshold + knee) { return luma - threshold; }", "if (luma >= threshold + knee) { return luma; }", "a jump where the bright pass begins", ""),
    (SRC + "gfx/frame_graph.cpp", "a.store_op = consumed ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE;", "a.store_op = SDL_GPU_STOREOP_DONT_CARE;", "a pass's result is thrown away before it is read", ""),
    (SRC + "core/actions.cpp", "return in_range(id) && held_[id.index] != 0u && held_prev_[id.index] == 0u;", "return in_range(id) && held_[id.index] != 0u;", "a press that lasts as long as the key is down", ""),
    (SRC + "phys/character.cpp", "c.velocity = (c.position - start) * (1.0f / h);", "c.velocity = displacement * (1.0f / h);", "a character against a wall reports the speed it asked for", ""),
    # ---- into the renderer (9.5)
    (SRC + "gfx/cascade.cpp", "slice_corners(cam, near_d, far_d), casters", "slice_corners(cam, near_d, 0.5f * far_d), casters", "a cascade ends before the next begins", ""),
    (SRC + "gfx/renderable.cpp", "        (void)ecs::set_parent(world, part, whole);\n", "", "a model's parts stay behind when it is moved", ""),
    # ---- measuring, and what it found (9.6)
    (SRC + "core/timeline.cpp", "while (!open.empty() && e.begin < open.back().begin)", "while (false)", "a zone is charged for its neighbours", ""),
    (SRC + "core/timeline.cpp", "        b.ready.store(0, std::memory_order_relaxed);\n", "", "a new recording has the old one in it", ""),
    (SRC + "core/jobs.cpp", "                flush_denormals();\n", "", "workers compute with denormals", "on Linux a thread inherits the setting from the one that made it; elsewhere it does not"),
    (SRC + "gfx/instancing.cpp", "if (groups.size() * 2 > table.size())", "if (groups.size() + 1 > table.size())", "the table of kinds fills up before it grows", "it only gets slow: with one place left a search still ends"),
    (SRC + "gfx/instancing.cpp", "out_instances[static_cast<std::size_t>(next++)]", "out_instances[static_cast<std::size_t>(next)]", "every instance of a batch in the same place", ""),
    # ---- memory (9.7)
    (SRC + "core/arena.cpp", "std::size_t at = align_up(used_, align);", "std::size_t at = used_;", "an arena forgets to align", ""),
    (SRC + "core/arena.cpp", "        first_block_ = std::max(first_block_, all);\n        add_block(all);", "        add_block(1);", "an arena that was too small is so in every frame", ""),
    (SRC + "core/arena.cpp", "    used_ = m.used;", "    used_ = 0;", "a scope gives back what was there before it", ""),
    (INC + "core/block_pool.hpp", "        std::destroy_at(p);\n", "", "a pool forgets the destructor", ""),
    (INC + "core/jobs.hpp", "            std::destroy_at(&w);\n", "", "what a job captured is never destroyed", ""),
    # ---- scenes (9.8)
    (SRC + "core/text_tree.cpp", "static_cast<float>(back * unit) == v", "true", "six digits are enough for everybody", ""),
    (SRC + "core/text_tree.cpp", "if (char* const point = std::strchr(buffer, '.')) { *point = decimal_point(); }", "", "a point is a comma in some countries", "only where such a locale is installed"),
    (SRC + "core/text_tree.cpp", "if (ends_.size() == static_cast<std::size_t>(k_text_depth))", "if (false)", "braces without end", ""),
    (SRC + "scene/scene_file.cpp", "if (p.size() > 0 && !types_.knows(id))", "if (false)", "a component that nobody described is dropped in silence", ""),
    (SRC + "scene/scene_file.cpp", "        if (std::string kept = unknown.take(); !kept.empty()) { world_.add(e, unread_components{std::move(kept)}); }\n", "", "what is not known is not kept", ""),
    (SRC + "core/save_file.cpp", "write_whole(beside.c_str(), bytes)", "SDL_SaveFile(beside.c_str(), bytes.data(), bytes.size())", "a full disk and nobody says so", ""),
    (SRC + "core/save_file.cpp", "    const std::string beside = std::string(path) + \".new\";", "    const std::string beside = path;", "a scene is written over the old one", ""),
    (SRC + "scene/scene_file.cpp", "field<&sky_settings::sun_angular_radius_deg>(\"sun_radius\")", "", "a member that is not described", ""),
    (SRC + "asset/asset_store.cpp", "            out = known;\n", "            out.meshes = known.meshes;\n", "a model without places the second time", ""),
    # ---- files that change (9.9)
    (SRC + "core/file_watcher.cpp", "f.moving && now - f.moved_at >= still_", "f.moving", "half a file is reported", ""),
    (SRC + "core/file_watcher.cpp", "        f.moved_at = now;\n", "", "a file that is still being written counts as still", ""),
    (SRC + "core/file_watcher.cpp", ", static_cast<double>(files_.size()));\n    before_ = now;", ", 1.0e18);\n    before_ = now;", "after a pause every question that was not asked is", ""),
    (SRC + "asset/asset_store.cpp", "            *old = std::move(*fresh.meshes_.get(h));\n", "", "a mesh is read again and thrown away", ""),
    (SRC + "asset/asset_store.cpp", "{ ours(*map); }", "{}", "a material keeps the handles of another store", ""),
    (SRC + "asset/asset_store.cpp", "            for (const mesh_handle m : made) { (void)release_mesh(m); }\n", "", "what was made from the old one stays", ""),
    # ---- the editor (9.10)
    (SRC + "ui/edit_session.cpp", "    steps_.resize(at_ + 1);   // whatever was undone is gone when something else is done\n", "", "what was undone comes back after something else", ""),
    (SRC + "ui/edit_session.cpp", "if (!save_file(path, steps_[at_].text))", "if (!save_file(path, now(\"\").text))", "the world as it plays is saved, and not the level", ""),
    (SRC + "ui/edit_session.cpp", "            *t = transform_from_affine(inverse_affine(above) * where).value;\n", "            (void)where;\n", "what is hung elsewhere jumps", ""),
    (SRC + "ui/edit_session.cpp", "? r.order[steps_[i].selected - 1] : ecs::null_entity;", "? selected_ : ecs::null_entity;", "after undo another thing is selected, or none", ""),
    (SRC + "scene/scene_file.cpp", "if (e.valid()) { *static_cast<entity*>(r.field->at(r.type->find(world_, r.from))) = e; }", "if (e.valid()) {}", "a copy forgets what it referred to", ""),
    # ---- gizmos (9.11)
    (SRC + "ui/gizmo.cpp", "turned_ += shortest_angle_delta(last_angle_, amount);", "turned_ = shortest_angle_delta(amount_, amount);", "a ring never goes round more than half", ""),
    (SRC + "ui/gizmo.cpp", "        t.rotation = normalised(conjugate(out) * quat_from_axis_angle(start_.axis[i], angle) * out * before_.rotation);", "        t.rotation = normalised(quat_from_axis_angle(start_.axis[i], angle) * before_.rotation);", "a turn forgets the parent", ""),
    (SRC + "ui/gizmo.cpp", "std::fabs(now - was) < 0.5f * pixel ? was : ", "", "what nobody has moved gets other digits", ""),
    (SRC + "ui/gizmo.cpp", "    f.size = k_arrow_pixels * view.pixel_at(f.centre);", "    f.size = 1.0f;", "handles are far away when the thing is", ""),
    (SRC + "ui/pick.cpp", "phys::triangle{corner(0), corner(1), corner(2)}, best.t);", "phys::triangle{corner(0), corner(1), corner(2)}, 1.0f);", "the last that is found, and not the nearest", ""),
    (SRC + "ui/pick.cpp", "world.alive(best.owner) && world.has<generated>(best.owner)", "false", "a part is selected, and not the whole", ""),
    # ---- a program on its own (9.12)
    (SRC + "core/log.cpp", "    without_buffer(file);\n", "", "a crash takes the log with it", ""),
    (SRC + "core/log.cpp", "priority >= SDL_LOG_PRIORITY_ERROR && g_first_error.empty()", "priority >= SDL_LOG_PRIORITY_ERROR", "the last thing that went wrong is shown, and not the first", ""),
    # ---- what a game stands on (9.14)
    (SRC + "core/input.cpp", "keys_[i] = keys_[i] || tapped_[i];", "", "a short tap is no tap", ""),
    (SRC + "scene/physics_scene.cpp", "mirrored ? 2 : 1", "mirrored ? 1 : 1", "one falls through a mirror image", ""),
    (SRC + "scene/physics_scene.cpp", " - rotate(turn, middle_[i]);", ";", "a thing jumps to the middle of its box", ""),
    (SRC + "scene/physics_scene.cpp", "k_knock_speed = 0.6f", "k_knock_speed = 0.1f", "one hears things lie", ""),
    (SRC + "scene/physics_scene.cpp", "lerp(before_[i].position, b.state.position, alpha)", "b.state.position", "pictures show steps, and nothing in between", ""),
    (SRC + "scene/figure.cpp", ' + "@" + std::to_string(owner.bits)', "", "two figures share a skin", ""),
    (SRC + "scene/figure.cpp", "blend_poses(from_, to_, weight, pose_)", "blend_poses(from_, to_, 1.0f - weight, pose_)", "a blend goes the wrong way", ""),
]

# These want a graphics card: `--gpu` (Lesson 9.5). The first seven were in the engine on the
# day the renderer was written, and one of them for twenty lessons.
WR = SRC + "gfx/world_renderer.cpp"
GPU_MUTANTS = [
    (INC + "gfx/gpu_assets.hpp", "std::deque<mesh_slot> meshes_;", "std::vector<mesh_slot> meshes_;", "uploaded meshes move while others are being uploaded", ""),
    (SRC + "gfx/gpu_skybox.cpp", "raw.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;", "", "the sky faces away from us, and is culled", ""),
    (WR, "    no_sun.sun_radiance = {0.0f, 0.0f, 0.0f};\n", "", "the sun shines twice, once as a light and once as sky", ""),
    (SRC + "gfx/shadow.cpp", "int resolution,\n                           float near_plane)\n{\n    near_plane = std::max(near_plane, light.clear);", "int resolution,\n                           float near_plane)\n{", "a lamp cannot shine out of its lantern", ""),
    (WR, "r.closed && !mirrors(w.matrix)", "r.closed", "a mirrored thing is inside out", ""),
    (WR, "return a.first > b.first;", "return a.first < b.first;", "glass drawn from the front", ""),
    (SRC + "gfx/gpu_assets.cpp", "if (s.generation == h.generation() && !s.stale) { return s.mesh", "if (s.generation != 0 && !s.stale) { return s.mesh", "a new mesh in an old slot is drawn as the old one", ""),
    (SRC + "gfx/gpu_texture.cpp", "source.offset = offset;", "source.offset = 0;", "every side of a sky is the same one", ""),
    (SRC + "gfx/gpu_assets.cpp", "source->space() == texel_space::srgb", "false", "a colour map uploaded as data", ""),
    (SRC + "gfx/gpu_skybox.cpp", "SDL_GPU_COMPAREOP_LESS_OR_EQUAL", "SDL_GPU_COMPAREOP_LESS", "the sky is at the far plane, and only nearer things pass", ""),
    (WR, "frustum_of(cam.clip_from_world)", "frustum_of(camera.clip_from_world)", "only what the camera sees casts a shadow", ""),
    (WR, "transformed(assets.bounds(r.mesh), w.matrix)", "assets.bounds(r.mesh)", "culled by where it was modelled and not where it is", ""),
    (WR, "normalised_or(linear_of(w.matrix) * l.direction, l.direction)", "l.direction", "a lamp moves with its entity and does not turn with it", ""),
    (WR, "p.casters.back().mesh != items[i].mesh || ", "", "casters of every kind drawn as the first of them", ""),
    (WR, "p.casters.push_back({items[i].mesh, static_cast<int>(instances.size()), 0});", "p.casters.push_back({items[i].mesh, 0, 0});", "shadow draws take the scene's placements", ""),
    (WR, "if (instances_buffer.size() < bytes)", "if (!instances_buffer.valid())", "the first frame decides how much may ever be drawn at once", ""),
    # ---- while it runs (9.9)
    (SRC + "gfx/world_renderer.cpp", "if (needs && !(now[i] == (*needs)[i]))", "if (false)", "a shader that reads what nobody binds", ""),
    (SRC + "gfx/world_renderer.cpp", "    if (fresh == nullptr) { return false; }\n\n    // The card may be busy", "    if (fresh == nullptr) { st_->programs.reset(); return false; }\n\n    // The card may be busy", "a shader that does not work takes the old ones with it", ""),
    # ---- lines (9.11)
    (SRC + "gfx/gpu_lines.cpp", "{0.5f * width, 0.5f * height}", "{width, height}", "lines are half as wide as they say", ""),
]


def flags_of(build, name):
    """The compiler and flags the build itself used for a file: the only ones that prove anything."""
    with open(os.path.join(build, "compile_commands.json"), encoding="utf-8") as fh:
        for entry in json.load(fh):
            if entry["file"].endswith(name):
                words = entry["command"].split() if "command" in entry else entry["arguments"]
                cut = words.index("-c") if "-c" in words else len(words)
                out = [w for i, w in enumerate(words[:cut]) if w != "-o" and (i == 0 or words[i - 1] != "-o")]
                return [w for w in out if w != "-Werror"], entry["directory"]
    sys.exit(f"mutate: {name} is not in {build}/compile_commands.json")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--only", default="", help="only mutants whose file or description contains this")
    ap.add_argument("--groups", nargs="*", default=[], help="run only these test groups against each mutant")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--gpu", action="store_true", help="the renderer's mutants, against gpu_tests")
    ap.add_argument("--quiet", action="store_true", help="print survivors only")
    args = ap.parse_args()
    build = os.path.abspath(args.build)

    with open(os.path.join(build, "tests", "link_gpu.txt" if args.gpu else "link.txt"), encoding="utf-8") as fh:
        parts = fh.read().split("\n")
    objects, libraries = parts[0].split(";"), [p for p in parts[1].split(";") if p]
    unit_flags, unit_dir = flags_of(build, "tests/unit/main.cpp")
    folder = os.path.join(ROOT, "tests/gpu" if args.gpu else "tests/unit")
    units = sorted(os.path.join(folder, f) for f in os.listdir(folder) if f.endswith(".cpp"))
    if args.gpu:
        units.append(os.path.join(ROOT, "tests/unit/main.cpp"))
        if sys.platform == "linux":
            os.environ.setdefault("SDL_VIDEODRIVER", "offscreen")
    tmp = tempfile.mkdtemp(prefix="mutate_")
    wanted = [m for m in (GPU_MUTANTS if args.gpu else MUTANTS) if args.only.lower() in (m[0] + " " + m[3]).lower()]

    def run(cmd, cwd, timeout=120):
        try:
            p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors="replace", timeout=timeout)
            return p.returncode, p.stdout + p.stderr
        except subprocess.TimeoutExpired:
            return 124, "timed out"

    # Which headers each test file ends up including, asked of the compiler once: a mutant in
    # a header concerns only the tests that see it.
    def headers_of(unit):
        _, out = run([*unit_flags, "-MM", unit], unit_dir)
        return {m for m in re.findall(r"engine/include/(\S+)", out)}
    with ThreadPoolExecutor(args.jobs) as pool:
        included = dict(zip(units, pool.map(headers_of, units)))

    def trial(index):
        path, old, new, what, known = wanted[index]
        with open(os.path.join(ROOT, path), encoding="utf-8") as fh:
            text = fh.read()
        if text.count(old) < 1:
            return what, known, "stale", "the text it changes is not in " + path
        text = text.replace(old, new, 1)
        here = os.path.join(tmp, str(index))
        os.makedirs(here)
        link = list(objects)
        if path.startswith(INC):
            # Into a directory searched before the real one, and into the tests that use it.
            shadow = os.path.join(here, "include", path[len("engine/include/"):])
            os.makedirs(os.path.dirname(shadow))
            with open(shadow, "w", encoding="utf-8") as fh:
                fh.write(text)
            link = []
            for unit in units:
                if path[len(INC) - len("engine/"):] not in included[unit]:
                    link.append(next(o for o in objects if os.path.basename(o).startswith(os.path.basename(unit))))
                    continue
                obj = os.path.join(here, os.path.basename(unit) + ".o")
                code, out = run([unit_flags[0], "-I", os.path.join(here, "include"), *unit_flags[1:], "-c", unit, "-o", obj], unit_dir)
                if code != 0:
                    return what, known, "does not compile", out[:400]
                link.append(obj)
            # A header's users inside the library matter too: recompile the ones that name it.
            name = path[len("engine/include/"):]
            for folder, _, files in os.walk(os.path.join(ROOT, SRC)):
                for f in files:
                    source = os.path.join(folder, f)
                    if f.endswith(".cpp") and "<" + name + ">" in open(source, encoding="utf-8").read():
                        flags, where = flags_of(build, os.path.relpath(source, ROOT))
                        obj = os.path.join(here, f + ".lib.o")
                        code, out = run([flags[0], "-I", os.path.join(here, "include"), *flags[1:], "-c", source, "-o", obj], where)
                        if code != 0:
                            return what, known, "does not compile", out[:400]
                        link.append(obj)
        else:
            source = os.path.join(here, os.path.basename(path))
            with open(source, "w", encoding="utf-8") as fh:
                fh.write(text)
            flags, where = flags_of(build, path)
            obj = source + ".o"
            code, out = run([*flags, "-I", os.path.dirname(os.path.join(ROOT, path)), "-c", source, "-o", obj], where)
            if code != 0:
                return what, known, "does not compile", out[:400]
            link.append(obj)
        exe = os.path.join(here, "tests")
        code, out = run([unit_flags[0], *link, *libraries, "-o", exe], unit_dir)
        if code != 0:
            return what, known, "does not link", out[:400]
        if args.gpu:   # the program looks for them where it is
            shutil.copytree(os.path.join(build, "tests", "shaders"), os.path.join(here, "shaders"))   # one test takes one away (9.9)
        # Three times before it counts as a survivor: a bug that is a race can miss its moment,
        # on a machine that is busy with the other mutants.
        for _ in range(3):
            code, out = run([exe, *args.groups], ROOT, 60)
            if code != 0:
                break
        if code == 77:
            return what, known, "not run", out.strip()
        if code == 0:
            return what, known, "SURVIVED", ""
        killers = re.findall(r"^FAILED (\S+)", out, re.M)
        return what, known, "caught", ", ".join(killers[:2]) + (f" and {len(killers) - 2} more" if len(killers) > 2 else "") or f"exit code {code}"

    with ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(trial, range(len(wanted))))
    shutil.rmtree(tmp, ignore_errors=True)

    survivors = broken = 0
    last = ""
    for (path, *_), (what, known, verdict, detail) in zip(wanted, results):
        survivors += verdict == "SURVIVED" and not known
        broken += verdict not in ("SURVIVED", "caught")
        if args.quiet and verdict == "caught":
            continue
        folder = os.path.basename(path)
        print(f"{folder if folder != last else '':18s} {verdict if not known or verdict == 'caught' else 'survived':9s} {what}"
              + (f"   [{detail}]" if detail else "") + (f"   (known: {known})" if known and verdict == "SURVIVED" else ""))
        last = folder
    caught = sum(r[2] == "caught" for r in results)
    print(f"\n{caught} of {len(results)} caught; {sum(r[2] == 'SURVIVED' for r in results)} survived"
          + (f"; {broken} could not be tried" if broken else ""))
    return survivors + broken


if __name__ == "__main__":
    sys.exit(min(main(), 100))
