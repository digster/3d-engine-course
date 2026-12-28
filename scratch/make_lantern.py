"""scratch/make_lantern.py — author Lesson 6.19's lantern in Blender, bake it, export it.

Run from the repository root (written and run on the `bpy` 4.2.0 module):

    blender --background --factory-startup --python scratch/make_lantern.py

    (or, with no Blender installed:
     uv venv --python 3.11 .bpy
     uv pip install --python .bpy/bin/python bpy==4.2.0 \\
         --extra-index-url https://download.blender.org/pypi/
     .bpy/bin/python scratch/make_lantern.py)

It writes one file, assets/lantern.glb: a painted iron lantern whose material uses every
slot the core glTF material has, with all four images inside the file.

WHY IT IS BAKED AND NOT PAINTED. A texture made by a formula in this script would have
exactly the channels this lesson expects in exactly the places it expects them. So the
surface is authored the way an artist does it — procedural materials, with wear where
Cycles' bevel node finds an edge — and BAKED to images by Cycles, which lays them out
over UVs that Blender's own unwrapper made. The packing (occlusion in R, roughness in G,
metal in B), the samplers, the emissive-strength extension and the container are the
exporter's.

The course ships no third-party geometry (Lesson 3.5); this is ours, by script.
"""
import math
import os

import bpy      # first: `bmesh` and `mathutils` live inside it when Blender is a module
import bmesh
import numpy as np

SIZE = 512
OUT = os.path.join(os.getcwd(), "assets", "lantern.glb")


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()


# ---- the parts ---------------------------------------------------------------
#
# Each is its own little mesh with a material index: 0 painted iron, 1 glowing glass.

def slots():
    return [bpy.data.materials.get(n) or bpy.data.materials.new(n) for n in ("iron", "glass")]


def part(kind, slot, location=(0, 0, 0), rotation=(0, 0, 0), bevel=0.0, **kw):
    bm = bmesh.new()
    if kind == "cube":
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=kw["size"], verts=bm.verts)
    elif kind == "cone":
        bmesh.ops.create_cone(bm, cap_ends=True, segments=kw["segments"], radius1=kw["r1"], radius2=kw["r2"],
                              depth=kw["depth"])
    elif kind == "ball":
        bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=kw["r"])
    mesh = bpy.data.meshes.new(kind)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(kind, mesh)
    obj.location, obj.rotation_euler = location, rotation
    bpy.context.collection.objects.link(obj)
    for m in slots():                                     # or `join` forgets which part was which
        mesh.materials.append(m)
    if bevel > 0.0:
        m = obj.modifiers.new("bevel", "BEVEL")
        m.width, m.segments, m.limit_method = bevel, 2, "ANGLE"
    for p in obj.data.polygons:
        p.material_index = slot
    return obj


def build():
    turn = math.pi / 8
    objs = [
        part("cone", 0, (0, 0, 0.06), (0, 0, turn), 0.018, segments=8, r1=0.52, r2=0.48, depth=0.12),
        part("cone", 0, (0, 0, 0.165), (0, 0, turn), 0.012, segments=8, r1=0.42, r2=0.40, depth=0.09),
        part("cone", 1, (0, 0, 0.62), (0, 0, turn), 0.0, segments=8, r1=0.335, r2=0.335, depth=0.82),
        part("cone", 0, (0, 0, 1.07), (0, 0, turn), 0.012, segments=8, r1=0.44, r2=0.46, depth=0.08),
        part("cone", 0, (0, 0, 1.24), (0, 0, turn), 0.018, segments=8, r1=0.46, r2=0.13, depth=0.26),
        part("cone", 0, (0, 0, 1.41), (0, 0, turn), 0.010, segments=8, r1=0.13, r2=0.10, depth=0.09),
    ]
    for i in range(8):                                    # bars, at the corners of the glass
        a = i * math.pi / 4
        objs.append(part("cube", 0, (0.365 * math.cos(a), 0.365 * math.sin(a), 0.62), (0, 0, a), 0.010,
                         size=(0.05, 0.05, 0.84)))
        objs.append(part("ball", 0, (0.455 * math.cos(a), 0.455 * math.sin(a), 0.125), r=0.022))
    bpy.ops.mesh.primitive_torus_add(major_segments=32, minor_segments=10, major_radius=0.15, minor_radius=0.022,
                                     location=(0, 0, 1.60), rotation=(math.pi / 2, 0, 0))
    objs.append(bpy.context.object)
    objs[-1].data.materials.append(slots()[0])

    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        for m in list(o.modifiers):
            bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    lantern = bpy.context.object
    lantern.name = "lantern"
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(40))
    lantern.data.name = "lantern"
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris()          # a tangent frame needs triangles to be computed on
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.006)
    bpy.ops.object.mode_set(mode="OBJECT")
    return lantern


# ---- the procedural surface ----------------------------------------------------

class Nodes:
    def __init__(self, material):
        material.use_nodes = True
        self.t = material.node_tree
        self.t.nodes.clear()

    def add(self, kind, **inputs):
        n = self.t.nodes.new(kind)
        for k, v in inputs.items():
            if hasattr(v, "node"):
                self.t.links.new(v, n.inputs[k])
            else:
                n.inputs[k].default_value = v
        return n

    def link(self, a, b):
        self.t.links.new(a, b)


def mix(n, factor, a, b):
    m = n.add("ShaderNodeMix")
    m.data_type = "RGBA"
    n.link(factor, m.inputs[0])
    for slot, v in ((6, a), (7, b)):
        if hasattr(v, "node"):
            n.link(v, m.inputs[slot])
        else:
            m.inputs[slot].default_value = v
    return m.outputs[2]


def ramp(n, value, lo, hi):
    m = n.add("ShaderNodeMapRange", **{"Value": value, "From Min": lo, "From Max": hi})
    return m.outputs["Result"]


def surface(material, glass):
    """The material, as sockets: base, roughness, metal, glow, height."""
    n = Nodes(material)
    coords = n.add("ShaderNodeTexCoord").outputs["Object"]
    if glass:
        z = n.add("ShaderNodeSeparateXYZ", Vector=coords).outputs["Z"]
        up = ramp(n, z, 1.0, 0.30)
        swirl = n.add("ShaderNodeTexNoise", Vector=coords, Scale=5.0, Detail=2.0).outputs["Fac"]
        heat = n.add("ShaderNodeMath", **{})
        heat.operation = "MULTIPLY"
        n.link(up, heat.inputs[0])
        n.link(swirl, heat.inputs[1])
        hot = ramp(n, heat.outputs[0], 0.05, 0.55)
        return n, dict(base=(0.30, 0.16, 0.05, 1), rough=0.12, metal=0.0,
                       glow=mix(n, hot, (0.55, 0.10, 0.01, 1), (1.0, 0.72, 0.28, 1)), height=None)

    # Paint, worn through to iron along the edges and in blotches. An edge is where a
    # normal averaged over a centimetre and a half disagrees with the face's own.
    round_normal = n.add("ShaderNodeBevel", Radius=0.018).outputs["Normal"]
    agree = n.add("ShaderNodeVectorMath")
    agree.operation = "DOT_PRODUCT"
    n.link(round_normal, agree.inputs[0])
    n.link(n.add("ShaderNodeNewGeometry").outputs["True Normal"], agree.inputs[1])
    edge = ramp(n, agree.outputs["Value"], 0.985, 0.90)
    fine = n.add("ShaderNodeTexNoise", Vector=coords, Scale=14.0, Detail=5.0).outputs["Fac"]
    blot = ramp(n, n.add("ShaderNodeTexNoise", Vector=coords, Scale=3.2, Detail=5.0).outputs["Fac"], 0.62, 0.65)
    chipped = n.add("ShaderNodeMath")
    chipped.operation = "MULTIPLY"
    n.link(edge, chipped.inputs[0])
    n.link(ramp(n, fine, 0.30, 0.55), chipped.inputs[1])
    worn = n.add("ShaderNodeMath")
    worn.operation = "MAXIMUM"
    n.link(chipped.outputs[0], worn.inputs[0])
    n.link(blot, worn.inputs[1])
    bare = ramp(n, worn.outputs[0], 0.35, 0.60)
    paint = mix(n, fine, (0.016, 0.075, 0.060, 1), (0.030, 0.130, 0.100, 1))
    rough = n.add("ShaderNodeMix")
    n.link(bare, rough.inputs[0])
    n.link(ramp(n, fine, -0.6, 1.6), rough.inputs[2])     # paint: about a half, mottled
    rough.inputs[3].default_value = 0.28                   # iron: polished by hands
    height = n.add("ShaderNodeMath")
    height.operation = "SUBTRACT"
    n.link(fine, height.inputs[0])
    n.link(bare, height.inputs[1])
    return n, dict(base=mix(n, bare, paint, (0.56, 0.52, 0.47, 1)), rough=rough.outputs[0], metal=bare,
                   glow=(0, 0, 0, 1), height=height.outputs[0])


def as_colour(n, v):
    if hasattr(v, "node"):
        return v
    c = n.add("ShaderNodeRGB")
    c.outputs[0].default_value = v if isinstance(v, tuple) else (v, v, v, 1)
    return c.outputs[0]


# ---- the bake --------------------------------------------------------------------

def bake(lantern, channel):
    """One channel of the procedural surface, over the lantern's own UVs, as floats."""
    image = bpy.data.images.new(channel, SIZE, SIZE, float_buffer=True)
    image.colorspace_settings.name = "Non-Color"
    for i, m in enumerate(lantern.data.materials):
        n, s = surface(m, glass=(i == 1))
        out = n.add("ShaderNodeOutputMaterial")
        if channel in ("normal", "occlusion"):
            bsdf = n.add("ShaderNodeBsdfDiffuse")
            if s["height"] is not None and channel == "normal":
                bump = n.add("ShaderNodeBump", Strength=0.35, Distance=0.01, Height=s["height"])
                n.link(bump.outputs["Normal"], bsdf.inputs["Normal"])
            n.link(bsdf.outputs[0], out.inputs["Surface"])
        else:
            e = n.add("ShaderNodeEmission", Color=as_colour(n, s[channel]))
            n.link(e.outputs[0], out.inputs["Surface"])
        target = n.add("ShaderNodeTexImage")
        target.image = image
        n.t.nodes.active = target
    kind = {"normal": "NORMAL", "occlusion": "AO"}.get(channel, "EMIT")
    bpy.context.scene.cycles.samples = 64 if channel == "occlusion" else 4
    bpy.ops.object.bake(type=kind, margin=8, use_clear=True)
    px = np.empty(SIZE * SIZE * 4, dtype=np.float32)
    image.pixels.foreach_get(px)
    return px.reshape(SIZE, SIZE, 4)


def to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, 12.92 * c, 1.055 * np.power(c, 1 / 2.4) - 0.055)


def picture(name, rgb, colour):
    """An 8-bit image in the file. `colour` says whether the numbers are light or data."""
    image = bpy.data.images.new(name, SIZE, SIZE)
    image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    px = np.ones((SIZE, SIZE, 4), dtype=np.float32)
    # Eight bits of a noisy surface do not compress. Round to steps the eye cannot see.
    px[..., :3] = np.round((to_srgb(rgb) if colour else np.clip(rgb, 0, 1)) * 63.0) / 63.0
    image.pixels.foreach_set(px.ravel())
    image.pack()
    return image


def final_material(images):
    m = bpy.data.materials.new("painted iron and glass")
    m.use_backface_culling = True                  # a closed object: not doubleSided
    n = Nodes(m)
    bsdf = n.add("ShaderNodeBsdfPrincipled")
    n.link(bsdf.outputs[0], n.add("ShaderNodeOutputMaterial").inputs["Surface"])

    def tex(key):
        t = n.add("ShaderNodeTexImage")
        t.image = images[key]
        return t.outputs["Color"]
    n.link(tex("base"), bsdf.inputs["Base Color"])
    orm = n.add("ShaderNodeSeparateColor", Color=tex("orm"))
    n.link(orm.outputs["Green"], bsdf.inputs["Roughness"])
    n.link(orm.outputs["Blue"], bsdf.inputs["Metallic"])
    nm = n.add("ShaderNodeNormalMap", Color=tex("normal"))
    n.link(nm.outputs[0], bsdf.inputs["Normal"])
    n.link(tex("glow"), bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 6.0

    # Where the exporter looks for an occlusion texture: a node group by this name.
    group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
    group.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    g = n.t.nodes.new("ShaderNodeGroup")
    g.node_tree = group
    n.link(orm.outputs["Red"], g.inputs["Occlusion"])
    return m


def main():
    clear()
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.seed = 619
    scene.world = bpy.data.worlds.new("world")
    scene.world.light_settings.distance = 0.5

    lantern = build()
    bpy.ops.object.select_all(action="DESELECT")
    lantern.select_set(True)
    bpy.context.view_layer.objects.active = lantern

    maps = {k: bake(lantern, k) for k in ("base", "rough", "metal", "glow", "normal", "occlusion")}
    orm = np.stack([maps["occlusion"][..., 0], maps["rough"][..., 0], maps["metal"][..., 0]], axis=-1)
    images = {"base": picture("lantern_base", maps["base"][..., :3], True),
              "orm": picture("lantern_orm", orm, False),
              "normal": picture("lantern_normal", maps["normal"][..., :3], False),
              "glow": picture("lantern_glow", maps["glow"][..., :3], True)}

    lantern.data.materials.clear()
    lantern.data.materials.append(final_material(images))
    for p in lantern.data.polygons:
        p.material_index = 0
    bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", export_apply=True, export_yup=True,
                              export_tangents=True, export_animations=False)
    print(f"wrote {OUT}: {os.path.getsize(OUT):,} bytes")


main()
