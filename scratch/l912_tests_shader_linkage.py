#!/usr/bin/env python3
"""tests/shader_linkage.py — do our vertex and pixel shaders fit together, on Direct3D as well? Lesson 9.12.

    python3 tests/shader_linkage.py build/shaders

Vulkan and Metal connect what a vertex shader gives to what a pixel shader takes by NUMBER: TEXCOORD1 to
TEXCOORD1. Direct3D 12 connects them by PLACE as well. The outputs lie one after another in registers,
the inputs do too, and each input must lie where its output does.

Both compilers count for themselves, and here is the trap. An input that the pixel shader never uses is not in
its list any more, so everything after it moves up. Our three bloom shaders use only the position, which our
compiler puts last. It was in register 1 on one side and in register 0 on the other, and Direct3D said "the
parameter is incorrect". For three and a half months nobody knew, because nobody had run it.

So this reads both lists out of the .dxil files, which any system can do, and compares. Exit code 77 if there are
no .dxil files, which is "skipped" for ctest.
"""
import pathlib
import re
import struct
import sys

# Which pixel shaders are used behind which vertex shader.
PAIRS = {
    "triangle.vert": ["triangle.frag"],
    "textured.vert": ["textured.frag"],
    "mesh.vert": ["mesh.frag"],
    "scene.vert": ["scene.frag"],
    "scene_instanced.vert": ["scene.frag"],
    "shadow.vert": ["shadow.frag"],
    "fullscreen.vert": ["tonemap.frag", "bloom_bright.frag", "bloom_down.frag", "bloom_up.frag"],
    "skybox.vert": ["skybox.frag"],
    "overlay.vert": ["overlay.frag"],
    "lines.vert": ["lines.frag"],
    "particle.vert": ["particle.frag"],
    "uniform_probe.vert": ["uniform_probe.frag"],
    "depth_probe.vert": ["depth_probe.frag", "texture_probe.frag", "matrix_probe.frag"],
}


def signature(path, part):
    """The list ISG1 (inputs) or OSG1 (outputs): {"TEXCOORD1": (register, which of xyzw)}."""
    data = path.read_bytes()
    assert data[:4] == b"DXBC", path
    for at in struct.unpack_from(f"<{struct.unpack_from('<I', data, 28)[0]}I", data, 32):
        if data[at:at + 4] == part:
            body = data[at + 8:]
            out = {}
            for i in range(struct.unpack_from("<I", body, 0)[0]):
                _, name, index, _, _, register, mask = struct.unpack_from("<IIIIIIB", body, 8 + 32 * i)
                out[f"{body[name:body.index(0, name)].decode()}{index}"] = (register, mask)
            return out
    return {}


def main():
    folder = pathlib.Path(sys.argv[1])
    if not list(folder.glob("*.dxil")):
        print("skipped: there are no .dxil files in", folder)
        return 77
    sources = {p.name[:-5] for p in (pathlib.Path(__file__).resolve().parent.parent / "shaders").glob("*.hlsl")}
    known = {s for v, fs in PAIRS.items() for s in (v, *fs)}
    wrong = [f"{s}: nobody has told PAIRS where it is used" for s in sorted(sources - known) if re.search(r"\.(vert|frag)$", s)]
    count = 0
    for vertex, pixels in PAIRS.items():
        given = signature(folder / f"{vertex}.dxil", b"OSG1")
        for pixel in pixels:
            count += 1
            for name, (register, mask) in signature(folder / f"{pixel}.dxil", b"ISG1").items():
                if name not in given:
                    wrong.append(f"{pixel} takes {name}, and {vertex} does not give it")
                elif given[name][0] != register or mask & ~given[name][1]:
                    wrong.append(f"{pixel} takes {name} from register {register}, and {vertex} puts it into {given[name][0]}: is there an input before it that is not used?")
    for w in wrong:
        print("  " + w)
    print(f"{count} pairs of shaders: " + ("they fit" if not wrong else f"{len(wrong)} do not fit"))
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main())
