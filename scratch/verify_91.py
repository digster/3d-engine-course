#!/usr/bin/env python3
"""scratch/verify_91.py — every number Lesson 9.1 prints, measured rather than asserted.

Run from the repository root, after one configure has fetched the dependencies:

    cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
    python3 scratch/verify_91.py              # about 20 s
    python3 scratch/verify_91.py --engine     # plus §4 and §7: builds the engine four times

    A  rules nobody was enforcing            §1
    B  which net catches which bug           §2
    C  a throw through code that cannot      §3
    D  what a throw costs                    §4
    E  what the flags do to the engine       §4, §7   (--engine)
    F  each rule's test can fail             §6
    G  the formatter and the code            §8

It needs GCC or Clang (both, if both are there). On Windows, `ctest` covers §6 and the
rest is about tools MSVC does not have.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

CHECKS = FAILURES = 0
STRICT = ("-Wall -Wextra -Wshadow -Wconversion -Wsign-conversion -Wdouble-promotion -Wold-style-cast "
          "-Wnon-virtual-dtor -Woverloaded-virtual -Wcast-qual -Wcast-align -Wundef -Werror").split()
RULES = ["-fno-exceptions", "-fno-rtti"]
OLD = ["-Wall", "-Wextra", "-Werror"]          # what engine_set_warnings said before this lesson
TMP = tempfile.mkdtemp(prefix="verify_91_")


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}")


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def run(cmd, timeout=60):
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout, errors="replace")
    return p.returncode, p.stdout + p.stderr


def source(name, text):
    path = os.path.join(TMP, name)
    with open(path, "w") as fh:
        fh.write(text)
    return path


def compiles(cxx, path, flags):
    code, out = run([cxx, "-std=c++20", "-O2", *flags, "-c", path, "-o", os.path.join(TMP, "x.o")])
    return code == 0, out


# ---- A ---------------------------------------------------------------------------

def section_a(compilers):
    rule("§1  RULES NOBODY WAS ENFORCING")
    names = [("throws", "a `throw` in the engine"), ("casts_down", "a `dynamic_cast`"),
             ("shadows", "a variable hiding the answer"), ("loses_digits", "a frame counter in a float")]
    print(f"    {'':34s}{'before':>10s}{'after':>10s}")
    for name, what in names:
        path = f"tests/build_rules/{name}.cpp"
        before = [compiles(c, path, OLD)[0] for c in compilers]
        after = [compiles(c, path, STRICT + RULES)[0] for c in compilers]
        word = lambda v: "compiles" if all(v) else "refused" if not any(v) else "mixed"   # noqa: E731
        print(f"    {what:34s}{word(before):>10s}{word(after):>10s}")
        check(all(before) and not any(after), f"A: {name}: allowed before, refused now")
    check(all(compiles(c, "tests/build_rules/control.cpp", STRICT + RULES)[0] for c in compilers), "A: and good code still compiles")


# ---- B ---------------------------------------------------------------------------

# Ten bugs, each in the shape the lesson beside it met or warned about, cut down to a program. `main`
# returns 0 if the answer looks right, so the last column is an ordinary test, and a "-"
# there is a bug whose answer looks right.
BUGS = [
    ("a frame counter in a float", "1.3", """
#include <cstdio>
int main() { float n = 0; for (int i = 0; i < 16777300; ++i) { n = static_cast<float>(i); }
  int frames = 16777217; float clock = frames; return static_cast<int>(clock) == frames && n > 0 ? 0 : 1; }"""),
    ("an inner variable hides the answer", "2.2", """
float nearest(const float* d, int n) { float best = 1e30f; for (int i = 0; i < n; ++i) { if (d[i] < best) { float best = d[i]; (void)best; } } return best; }
int main() { float d[3] = {3, 1, 2}; return nearest(d, 3) == 1.0f ? 0 : 1; }"""),
    ("not found is -1, used as an index", "5.4", """
#include <vector>
int find(const std::vector<int>& v, int x) { for (int i = 0; i < static_cast<int>(v.size()); ++i) { if (v[static_cast<unsigned>(i)] == x) return i; } return -1; }
int main() { std::vector<int> v(64, 7); volatile int want = 9; int at = find(v, want); return v[at] == 7 ? 0 : 1; }"""),
    ("one past the end", "2.12", """
#include <vector>
int main() { std::vector<int> v(64, 1); int s = 0; for (std::size_t i = 0; i <= v.size(); ++i) { s += v[i]; } return s == 64 ? 0 : 1; }"""),
    ("past the end, inside the capacity", "5.6", """
#include <vector>
int main() { std::vector<int> v; v.reserve(64); v.assign(3, 1); volatile std::size_t i = 3; int s = v[i]; return s == 0 ? 0 : 1; }"""),
    ("a span kept across a push_back", "5.8", """
#include <span>
#include <vector>
int main() { std::vector<int> v(4, 1); std::span<int> s = v; for (int i = 0; i < 1000; ++i) { v.push_back(2); } s[0] = 5; return v[0] == 5 ? 0 : 1; }"""),
    ("an enumerator the switch forgot", "3.7", """
enum class kind { ball, box, hull };
int faces(kind k) { switch (k) { case kind::ball: return 1; case kind::box: return 6; } return 0; }
int main() { return faces(kind::hull) == 0 ? 1 : 0; }"""),
    ("one over zero, in a slab test", "8.14", """
int main() { volatile float d = 0.0f; float inv = 1.0f / d; return inv > 1e30f ? 0 : 1; }"""),
    ("delete through the wrong base", "5.2", """
#include <cstdio>
static int alive = 1;
struct app { virtual int run() = 0; };
struct game final : app { int run() override { return 1; } ~game() { alive = 0; } };
int main() { app* a = new game; a->run(); delete a; return alive; }"""),
    ("65,536 stored in sixteen bits", "6.19", """
#include <cstdint>
#include <vector>
int main() { volatile int n = 70000; std::vector<std::uint16_t> index; for (int i = 0; i < n; ++i) { index.push_back(static_cast<std::uint16_t>(i)); }
  return index.back() == n - 1 ? 0 : 1; }"""),
]


def section_b(cxx):
    rule(f"§2  WHICH NET CATCHES WHICH BUG   ({os.path.basename(cxx)})")
    print(f"    {'':38s}{'-Wall':>7s}{'strict':>8s}{'checked':>9s}{'ASan':>6s}{'a test':>8s}")
    print(f"    {'':38s}{'-Wextra':>7s}{'':>8s}{'library':>9s}{'UBSan':>6s}")
    tally = [0] * 5

    def nets(i):
        what, lesson, text = BUGS[i]
        path = source(f"bug{i}.cpp", text)
        exe = os.path.join(TMP, f"bug{i}")
        row = [not run([cxx, "-std=c++20", "-O1", *OLD, "-c", path, "-o", exe + ".o"])[0] == 0,
               not run([cxx, "-std=c++20", "-O1", *STRICT, *RULES, "-c", path, "-o", exe + ".o"])[0] == 0]
        run([cxx, "-std=c++20", "-O1", "-D_GLIBCXX_ASSERTIONS", path, "-o", exe])
        row.append(run([exe])[0] < 0)                                   # stopped by a signal
        san = "-fsanitize=address,undefined,float-divide-by-zero,float-cast-overflow"
        run([cxx, "-std=c++20", "-O1", "-g", san, "-fno-sanitize-recover=all", path, "-o", exe + "s"])
        row.append("Sanitizer" in (o := run([exe + "s"])[1]) or "runtime error" in o)
        run([cxx, "-std=c++20", "-O1", path, "-o", exe])
        row.append(run([exe])[0] != 0)                                  # the program says so itself
        return what, lesson, row

    with ThreadPoolExecutor(4) as pool:
        rows = list(pool.map(nets, range(len(BUGS))))
    for what, lesson, row in rows:
        for k, v in enumerate(row):
            tally[k] += v
        mark = ["yes" if v else "-" for v in row]
        print(f"    {what:38s}{mark[0]:>7s}{mark[1]:>8s}{mark[2]:>9s}{mark[3]:>6s}{mark[4]:>8s}")
    print(f"    {'caught, of ' + str(len(rows)):38s}{tally[0]:>7d}{tally[1]:>8d}{tally[2]:>9d}{tally[3]:>6d}{tally[4]:>8d}")
    got = {r[0]: r[2] for r in rows}
    check(tally[1] > tally[0], "B1: the strict flags catch more than the old ones")
    check(all(any(r[2]) for r in rows), "B2: every one of them is caught by something")
    check(not any(got["65,536 stored in sixteen bits"][:4]), "B3: and one of them by nothing except a test")
    check(max(tally[:4]) < len(rows), "B4: no single net catches everything")


# ---- C ---------------------------------------------------------------------------

def section_c(cxx):
    rule(f"§3  A THROW THROUGH CODE THAT CANNOT   ({os.path.basename(cxx)})")
    game = source("game.cpp", '#include <stdexcept>\nvoid game_callback() { throw std::runtime_error("from the game"); }\n')
    engine = source("engine.cpp", """
#include <cstdio>
void game_callback();
struct guard { ~guard() { std::puts("released"); } };
void engine_frame() { guard g; game_callback(); std::puts("finished"); }
void engine_frame_noexcept() noexcept { guard g; game_callback(); }
""")
    caught = source("caught.cpp", """
#include <cstdio>
#include <exception>
void engine_frame(); void engine_frame_noexcept();
int main(int c, char**) { try { c > 1 ? engine_frame_noexcept() : engine_frame(); } catch (const std::exception&) { std::puts("caught"); } }
""")
    bare = source("bare.cpp", "void engine_frame(); void engine_frame_noexcept();\n"
                              "int main(int c, char**) { c > 1 ? engine_frame_noexcept() : engine_frame(); }\n")

    def story(main, flags, arg):
        objs = []
        for i, (src, fl) in enumerate(((game, []), (engine, flags), (main, []))):
            obj = os.path.join(TMP, f"c{i}.o")
            run([cxx, "-std=c++20", "-O2", *fl, "-c", src, "-o", obj])
            objs.append(obj)
        run([cxx, *objs, "-o", os.path.join(TMP, "c")])
        code, out = run([os.path.join(TMP, "c")] + (["x"] if arg else []))
        said = [w for w in ("released", "finished", "caught") if w in out]
        return ("ended at the throw" if code < 0 else ", ".join(said) or "nothing"), said, code

    print(f"    {'the engine is compiled':30s}{'main has':>14s}{'engine_frame':>24s}{'...declared noexcept':>26s}")
    table = {}
    for name, flags in (("with exceptions", []), ("with -fno-exceptions", RULES)):
        for has, main in (("a catch", caught), ("no catch", bare)):
            a, b = story(main, flags, False), story(main, flags, True)
            table[name, has] = (a, b)
            print(f"    {name:30s}{has:>14s}{a[0]:>24s}{b[0]:>26s}")
    on, off, end = table["with exceptions", "a catch"], table["with -fno-exceptions", "a catch"], table["with -fno-exceptions", "no catch"]
    check(on[0][1] == ["released", "caught"], "C1: ordinarily the guard is released on the way past")
    check(off[0][1] == ["caught"], "C2: without exceptions it is NOT, and the throw goes past anyway")
    check(on[1][2] < 0 and off[1][1] == ["caught"], "C3: ...and `noexcept` stops being a wall")
    check(end[0][2] < 0 and end[1][2] < 0, "C4: with no catch in the program, it ends where it was thrown")


# ---- D ---------------------------------------------------------------------------

THROW_COST = """
#include <algorithm>
#include <chrono>
#include <cstdio>
struct err { int code; };
volatile int sink;
[[gnu::noinline]] int by_throw(int n, bool fail) { if (n == 0) { if (fail) throw err{7}; return 1; } int r = by_throw(n - 1, fail); sink = r; return r + 1; }
[[gnu::noinline]] int by_code(int n, bool fail, int& out) { if (n == 0) { out = 1; return fail ? 7 : 0; } int e = by_code(n - 1, fail, out); if (e) return e; sink = out; ++out; return 0; }
template <class F> double best(F f, int n) { double b = 1e300; for (int r = 0; r < 25; ++r) { auto t = std::chrono::steady_clock::now(); for (int i = 0; i < n; ++i) f();
  b = std::min(b, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count() / n); } return b; }
int main() { long s = 0; for (int d : {1, 4, 16}) {
  double a = best([&] { s += by_throw(d, false); }, 20000), b = best([&] { int o; s += by_code(d, false, o); s += o; }, 20000);
  double c = best([&] { try { s += by_throw(d, true); } catch (const err& e) { s += e.code; } }, 1000), e = best([&] { int o; s += by_code(d, true, o); }, 20000);
  std::printf("%d %.2f %.2f %.1f %.2f\\n", d, a, b, c, e); } return s == 0; }
"""


def section_d(cxx):
    rule(f"§4  WHAT A THROW COSTS   ({os.path.basename(cxx)}, nanoseconds)")
    exe = os.path.join(TMP, "cost")
    run([cxx, "-std=c++20", "-O2", source("cost.cpp", THROW_COST), "-o", exe])
    print(f"    {'calls deep':>12s}{'works: throwing':>18s}{'returned code':>16s}{'fails: throwing':>18s}{'returned code':>16s}")
    rows = [[float(v) for v in line.split()] for line in run([exe])[1].splitlines()]
    for d, a, b, c, e in rows:
        print(f"    {int(d):>12d}{a:>18.1f}{b:>16.1f}{c:>18.0f}{e:>16.1f}")
    check(all(r[1] <= r[2] * 1.1 + 0.3 for r in rows), "D1: when nothing fails, exceptions are not the slower of the two")
    check(all(r[3] > 100 * r[4] for r in rows), "D2: when something does, they are hundreds of times slower")
    d, a, b, c, e = rows[0]
    print(f"    one call deep, they break even when one call in {(c - e) / max(b - a, 0.05):,.0f} fails")


# ---- E ---------------------------------------------------------------------------

BENCH = """
#include <engine/gfx/depth_buffer.hpp>
#include <engine/gfx/framebuffer.hpp>
#include <engine/gfx/gltf.hpp>
#include <engine/gfx/light.hpp>
#include <engine/gfx/raster.hpp>
#include <engine/gfx/texture.hpp>
#include <engine/phys/mesh_collider.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
using namespace engine;
template <class F> double best(F f) { double b = 1e300; for (int r = 0; r < 60; ++r) { auto t = std::chrono::steady_clock::now(); f();
  b = std::min(b, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count()); } return b; }
int main() { framebuffer fb(512, 512); depth_buffer db(512, 512); texture tx(64, 64); lighting l; fill_style s; s.shade = shading::lit; s.lights = &l; s.albedo.image = &tx; s.eye = {0, 0, 3};
  vertex a, b, c; a.x = a.y = b.x = 0; b.y = c.x = c.y = 511; a.normal = b.normal = c.normal = {0, 0, 1}; b.v = 1; c.u = c.v = 1;
  double r = best([&] { db.clear(); fill_triangle(fb, &db, a, b, c, s); });
  gltf_scene_data g; double p = best([&] { load_gltf("assets/courtyard.glb", g); });
  const mesh_data& m = g.primitives[0].geometry; phys::mesh_collider mc; double q = best([&] { mc.build(m.vertices, std::span<const std::uint16_t>(m.indices)); });
  std::printf("%.3f %.3f %.3f\\n", r, p, q); }
"""


def section_e(cxx, deps, sdl):
    rule(f"§4, §7  WHAT THE FLAGS DO TO THE ENGINE   ({os.path.basename(cxx)} -O2)")
    files = run(["git", "ls-files", "engine/src/*.cpp"])[1].split()
    inc = ["-Iengine/include"] + [a for d in ("sdl3-src/include", "stb-src", "cgltf-src", "imgui-src", "imgui-src/backends")
                                  for a in ("-isystem", f"{deps}/{d}")]
    variants = [("exceptions and RTTI", []), ("no exceptions", RULES[:1]), ("and no RTTI", RULES),
                ("and a checked library", RULES + ["-D_GLIBCXX_ASSERTIONS"])]
    bench = source("bench.cpp", BENCH)
    sizes, speeds = [], []
    for i, (name, flags) in enumerate(variants):
        out = os.path.join(TMP, f"v{i}")
        os.makedirs(out)
        with ThreadPoolExecutor(4) as pool:
            list(pool.map(lambda f: run([cxx, "-std=c++20", "-O2", "-DNDEBUG", *flags, *inc, "-c", f, "-o",      # noqa: B023
                                         os.path.join(out, f.replace("/", "_") + ".o")], 180), files))              # noqa: B023
        objs = [os.path.join(out, f) for f in sorted(os.listdir(out))]
        total = {}
        for line in run(["size", "-A", *objs])[1].splitlines():
            m = re.match(r"(\.text|\.eh_frame|\.gcc_except_table|\.rodata|\.data\.rel\.ro)\S*\s+(\d+)", line)
            if m:
                total[m.group(1)] = total.get(m.group(1), 0) + int(m.group(2))
        sizes.append(total)
        exe = os.path.join(TMP, f"bench{i}")
        need = [o for o in objs if re.search(r"src_(gfx|phys|core|asset|anim)", o)]
        code, msg = run([cxx, "-std=c++20", "-O2", "-DNDEBUG", *flags, *inc, bench, *need, f"-L{sdl}", "-lSDL3",
                         f"-Wl,-rpath,{sdl}", "-o", exe], 120)
        if code:
            print(msg[:500])
        speeds.append(exe)
    print(f"    {'bytes':24s}{'code':>10s}{'unwind':>9s}{'handlers':>10s}{'constants':>11s}{'total':>11s}")
    keys = (".text", ".eh_frame", ".gcc_except_table")
    base = None
    for (name, _), t in zip(variants, sizes):
        const = t.get(".rodata", 0) + t.get(".data.rel.ro", 0)
        whole = sum(t.get(k, 0) for k in keys) + const
        base = base or whole
        print(f"    {name:24s}{t.get('.text', 0):>10,d}{t.get('.eh_frame', 0):>9,d}{t.get('.gcc_except_table', 0):>10,d}{const:>11,d}"
              f"{whole:>11,d}  {100.0 * (whole - base) / base:+.1f} %")
    check(sizes[1].get(".gcc_except_table", 0) == 0, "E1: no function is left with a list of handlers")
    check(sizes[2][".text"] == sizes[1][".text"], "E2: RTTI was costing this engine no code at all")
    results = [[] for _ in variants]
    for _ in range(3):
        for i, exe in enumerate(speeds):
            results[i].append([float(v) for v in run([exe])[1].split()[-3:]])
    print(f"\n    {'milliseconds, best':24s}{'rasterizer':>12s}{'parse a .glb':>14s}{'build a tree':>14s}")
    best = [[min(r[k] for r in rs) for k in range(3)] for rs in results]
    for (name, _), b in zip(variants, best):
        print(f"    {name:24s}{b[0]:>12.2f}{b[1]:>14.3f}{b[2]:>14.2f}   "
              + "  ".join(f"{100.0 * (v / w - 1.0):+.1f} %" for v, w in zip(b, best[0])))
    check(all(abs(best[1][k] / best[0][k] - 1.0) < 0.05 for k in range(3)), "E3: exceptions off is no faster, and no slower")


# ---- F ---------------------------------------------------------------------------

def section_f(compilers):
    rule("§6  EACH RULE'S TEST CAN FAIL")
    with open("tests/CMakeLists.txt") as fh:
        reasons = dict(re.findall(r'engine_build_rule\((\w+)\s+"([^"]+)"\)', fh.read()))
    off = {"throws": "-fexceptions", "casts_down": "-frtti", "shadows": "-Wno-shadow", "loses_digits": "-Wno-conversion"}
    loose = {"throws": "exceptions", "casts_down": "fno-rtti", "shadows": "Wshadow", "loses_digits": "conversion"}
    for name, undo in off.items():
        path = f"tests/build_rules/{name}.cpp"
        ok = fooled = 0
        for cxx in compilers:
            flags = STRICT + RULES
            good, out = compiles(cxx, path, flags)
            gone, out_gone = compiles(cxx, path, flags + [undo])
            ok += (not good and re.search(reasons[name], out) is not None
                   and not (not gone and re.search(reasons[name], out_gone)))
            # An unrelated mistake, reported the way a build tool reports it: command first.
            broken = source("typo.cpp", "int f( { return 0; }\n")
            _, typo = compiles(cxx, broken, flags)
            echoed = " ".join([cxx, *flags, broken]) + "\n" + typo
            ok += re.search(reasons[name], echoed) is None
            fooled += re.search(loose[name], echoed) is not None
        check(ok == 2 * len(compilers), f"F: {name}: fails with the rule on, passes with it off, is not fooled by a typo")
        check(fooled == len(compilers), f"F: ...which the pattern \"{loose[name]}\" would have been")


# ---- G ---------------------------------------------------------------------------

def section_g():
    rule("§8  THE FORMATTER AND THE CODE")
    tool = shutil.which("clang-format")
    if tool is None:
        print("    no clang-format here; skipped")
        return
    files = run(["git", "ls-files", "engine/*.hpp", "engine/*.cpp", "demos/*.cpp", "demos/*.hpp"])[1].split()

    def changed(args):
        path, style = args
        with open(path, encoding="utf-8") as fh:
            old = fh.read().split("\n")
        new = subprocess.run([tool, f"--style={style}", path], capture_output=True, text=True).stdout.split("\n")
        import difflib
        same = sum(b.size for b in difflib.SequenceMatcher(None, old, new, autojunk=False).get_matching_blocks())
        return len(old), len(old) - same
    sample = [f for f in files if f.startswith("engine/src/")][::3]
    for style, name in (("Google", "Google's style, as it comes"), ("LLVM", "LLVM's, as it comes"), ("file", "our .clang-format")):
        with ThreadPoolExecutor(4) as pool:
            r = list(pool.map(changed, [(f, style) for f in sample]))
        total, diff = sum(a for a, _ in r), sum(b for _, b in r)
        print(f"    {name:32s} would change {diff:>6,d} of {total:,d} lines  ({100.0 * diff / total:.1f} %)")
    check(diff / total < 0.03, "G: our file describes the code we have")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--engine", action="store_true", help="also build the engine four ways (about a minute and a half)")
    ap.add_argument("--deps", default="build/_deps")
    ap.add_argument("--sdl", default="build/_deps/sdl3-build")
    args = ap.parse_args()
    compilers = [c for c in ("g++", "clang++") if shutil.which(c)]
    if not compilers:
        sys.exit("verify_91: neither g++ nor clang++ is on PATH")
    print("verify_91 — the build's own rules")
    print("compilers: " + "; ".join(run([c, "--version"])[1].splitlines()[0] for c in compilers))
    section_a(compilers)
    section_b(compilers[0])
    section_c(compilers[0])
    section_d(compilers[0])
    if args.engine:
        section_e(compilers[0], args.deps, args.sdl)
    section_f(compilers)
    section_g()
    shutil.rmtree(TMP, ignore_errors=True)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
