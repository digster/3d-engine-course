"""scratch/make_level.py — author Lesson 8.14's level in Blender, and export it.

Run from the repository root, with Blender 4.2 or later (written and run on the
`bpy` 4.2.0 module, which is Blender without its window):

    blender --background --factory-startup --python scratch/make_level.py

    (or, with no Blender installed:
     uv venv --python 3.11 .bpy
     uv pip install --python .bpy/bin/python bpy==4.2.0 \\
         --extra-index-url https://download.blender.org/pypi/
     .bpy/bin/python scratch/make_level.py)

It writes one file:

    assets/courtyard.glb       the level the `queries` demo walks on

WHY BLENDER. The same reason as 7.7b's mannequin: a triangle mesh written by the
person who writes the collider encodes that person's idea of a mesh twice, and
the collider passes. This file is triangulated, vertex-split and transformed by
a tool that shares nothing with the engine. The things it does to a mesh are the
things this lesson's code has to survive, and none of them was chosen by hand:

  * VERTICES ARE SPLIT at every hard edge, because glTF stores one normal per
    vertex. The cube-like parts arrive with three vertices at each corner, so
    two triangles that share an edge share NO index (§8 counts it).
  * BOOLEANS LEAVE SLIVERS. The house is a box with a door, two arched windows
    and a room cut out of it; the triangles around an arch are long and thin.
  * SIZES DIFFER BY 10,000 TO 1. The yard is two triangles of 128 square metres
    beside a fountain whose triangles are a few square centimetres.
  * NODES CARRY TRANSFORMS, some of them non-uniform scales on rotated rocks.

What IS ours is the geometry's design, authored by script so that anyone can
rebuild the file. The course ships no third-party geometry (Lesson 3.5).

Blender is z-up and the exporter turns the scene to glTF's y-up; the comments
below use Blender's axes.
"""
import math
import os
import random

import bpy      # first: `bmesh` and `mathutils` live inside it when Blender is a module
import bmesh
from mathutils import Vector, noise

OUT = os.path.join(os.getcwd(), "assets", "courtyard.glb")


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()


def make_object(name, bm, location=(0, 0, 0), rotation=(0, 0, 0), scale=(1, 1, 1)):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location = location
    obj.rotation_euler = rotation
    obj.scale = scale
    bpy.context.collection.objects.link(obj)
    return obj


def box(name, size, location, rotation=(0, 0, 0)):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    return make_object(name, bm, location, rotation)


def prism(name, profile, depth, location, rotation=(0, 0, 0)):
    """A polygon in the x-z plane, extruded along y by `depth`, centred on it."""
    bm = bmesh.new()
    front = [bm.verts.new((x, -0.5 * depth, z)) for x, z in profile]
    face = bm.faces.new(front)
    made = bmesh.ops.extrude_face_region(bm, geom=[face])
    verts = [v for v in made["geom"] if isinstance(v, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0, depth, 0), verts=verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return make_object(name, bm, location, rotation)


def smoothstep(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


def terrain():
    """48 m of hills around a flat middle: 60 x 60 quads, displaced by noise."""
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=60, y_segments=60, size=24.0)
    for v in bm.verts:
        r = math.hypot(v.co.x, v.co.y)
        k = smoothstep(10.0, 18.0, r)
        h = noise.fractal(Vector((v.co.x, v.co.y, 3.7)) * 0.11, 1.0, 2.0, 4)
        v.co.z = k * (1.2 + 2.6 * h)
    obj = make_object("terrain", bm)
    for p in obj.data.polygons:
        p.use_smooth = True
    return obj


def house():
    """A box, minus a room, a door and two arched windows."""
    walls = box("house", (7.0, 5.0, 3.6), (-4.0, 5.0, 1.9))
    cutters = [box("cut_room", (6.4, 4.4, 3.0), (-4.0, 5.0, 1.62)),
               box("cut_door", (1.4, 1.2, 2.2), (-4.0, 2.6, 1.2))]
    for i, x in enumerate((-6.2, -1.8)):
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=24, radius1=0.6, radius2=0.6, depth=1.2)
        cutters.append(make_object(f"cut_arch{i}", bm, (x, 2.6, 1.9), (math.pi / 2, 0, 0)))
        cutters.append(box(f"cut_sill{i}", (1.2, 1.2, 0.8), (x, 2.6, 1.5)))
    for c in cutters:
        m = walls.modifiers.new(c.name, "BOOLEAN")
        m.operation = "DIFFERENCE"
        m.solver = "EXACT"
        m.object = c
    bpy.context.view_layer.objects.active = walls
    for c in cutters:
        bpy.ops.object.modifier_apply(modifier=c.name)
    for c in cutters:
        bpy.data.objects.remove(c, do_unlink=True)
    return walls


def stairs():
    """Twelve 18 cm steps as ONE polygon, extruded: the sides are a 26-gon."""
    rise, tread, n = 0.18, 0.30, 12
    pts = [(0.0, 0.0)]
    for k in range(n):
        pts.append((k * tread, (k + 1) * rise))
        pts.append(((k + 1) * tread, (k + 1) * rise))
    pts.append((n * tread, 0.0))
    return prism("stairs", pts, 2.0, (2.2, 6.0, 0.1))


def main():
    random.seed(814)
    noise.seed_set(814)
    clear()

    terrain()
    box("yard", (16.0, 16.0, 0.3), (0.0, 0.0, -0.05))        # its top is z = 0.1: two triangles
    house()
    stairs()
    box("landing", (2.4, 2.0, 0.2), (7.0, 6.0, 2.16))        # where the stairs go, top z = 2.26
    box("landing_leg", (0.3, 1.6, 1.96), (7.9, 6.0, 1.08))

    run = 2.16 / math.tan(math.radians(30.0))
    prism("ramp", [(0.0, 0.0), (0.0, 2.16), (run, 0.0)], 2.0, (7.0, 5.0 - 0.0, 0.1),
          (0.0, 0.0, -math.pi / 2))                          # 30 degrees, walkable, down from the landing
    steep = 2.4 / math.tan(math.radians(55.0))
    prism("cliff", [(0.0, 0.0), (steep, 2.4), (steep, 0.0)], 4.0, (-7.2, -4.0, 0.1),
          (0.0, 0.0, math.pi))                               # 55 degrees: too steep

    for i in range(6):                                       # a colonnade
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=20, radius1=0.24, radius2=0.20, depth=2.6)
        c = make_object(f"column{i}", bm, (-5.0 + 2.0 * i, -6.6, 1.4))
        for p in c.data.polygons:
            p.use_smooth = len(p.vertices) == 4

    bpy.ops.mesh.primitive_torus_add(major_segments=48, minor_segments=16, major_radius=1.3,
                                     minor_radius=0.18, location=(2.0, -2.0, 0.28))
    bpy.context.object.name = "fountain"
    for p in bpy.context.object.data.polygons:
        p.use_smooth = True

    for i in range(9):                                       # rocks, on the hills
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.0)
        seed = Vector((3.1 * i, 7.7, 1.3))
        for v in bm.verts:
            v.co *= 1.0 + 0.45 * noise.noise(v.co * 1.4 + seed)
        a = 2.0 * math.pi * (i + 0.35 * random.random()) / 9.0
        r = random.uniform(11.0, 15.0)
        s = [random.uniform(0.7, 1.9) for _ in range(3)]
        make_object(f"rock{i}", bm, (r * math.cos(a), r * math.sin(a), 0.3),
                    [random.uniform(0.0, 6.0) for _ in range(3)], s)

    bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", export_apply=True, export_yup=True,
                              export_materials="NONE", export_texcoords=False, export_animations=False)
    print(f"wrote {OUT}: {os.path.getsize(OUT):,} bytes")


main()
