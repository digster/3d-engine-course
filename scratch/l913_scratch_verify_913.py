#!/usr/bin/env python3
"""scratch/verify_913.py — the measurements behind Lesson 9.13.

    python3 scratch/verify_913.py --names     A  does our reader find what Doxygen finds?                §3
    python3 scratch/verify_913.py --before    B  what the headers looked like on the day before           §2, §5
    python3 scratch/verify_913.py --noticed   C  does --check notice?                                    §5
    python3 scratch/verify_913.py --links     D  do all links lead somewhere?                            §4
    python3 scratch/verify_913.py --cost      E  time, and size                                          §3
    python3 scratch/verify_913.py --guide     F  is the guide's code the game's?                         §6

A needs Doxygen (`apt install doxygen`, `brew install doxygen`, `winget install doxygen`) and is skipped without. B needs
the history of the repository.
"""
import argparse
import collections
import glob
import html
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from cpp_reader import everything, read_header   # noqa: E402
BEFORE = "206c8d8"   # the last commit of Lesson 9.12
CHECKS = FAILURES = 0
TMP = tempfile.mkdtemp(prefix="verify_913_")


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}", flush=True)


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def run(*cmd, cwd=ROOT):
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors="replace", timeout=600)


def headers(root=ROOT):
    return sorted(glob.glob(f"{root}/engine/include/engine/**/*.hpp", recursive=True))


def ours():
    out = collections.Counter()
    for f in headers():
        for name, i in everything(read_header(f).items):
            if i.kind not in ("macro", "concept"):
                out[i.kind.replace("class", "struct").replace("union", "struct"), name.replace(" ", "")] += 1
    return out


def doxygens():
    with open(f"{TMP}/Doxyfile", "w", encoding="utf-8") as fh:
        fh.write(f"INPUT={ROOT}/engine/include\nRECURSIVE=YES\nFILE_PATTERNS=*.hpp\nEXTRACT_ALL=YES\nEXTRACT_STATIC=YES\nGENERATE_XML=YES\nGENERATE_HTML=NO\n"
                 f"GENERATE_LATEX=NO\nOUTPUT_DIRECTORY={TMP}\nQUIET=YES\nWARNINGS=NO\nXML_PROGRAMLISTING=NO\nMACRO_EXPANSION=NO\n")
    run("doxygen", f"{TMP}/Doxyfile")
    kinds = {"function": "function", "variable": "variable", "typedef": "type", "enum": "enum"}
    out = collections.Counter()
    for f in glob.glob(f"{TMP}/xml/*.xml"):
        if f.endswith("index.xml"):
            continue
        for c in ET.parse(f).getroot().iter("compounddef"):
            kind, name = c.get("kind"), c.findtext("compoundname")
            if kind not in ("struct", "class", "union", "namespace") or c.get("prot") not in (None, "public"):
                continue
            if kind != "namespace":
                out["struct", name.replace(" ", "")] += 1
            for m in c.iter("memberdef"):
                if m.get("prot") != "public" or m.get("kind") not in kinds:
                    continue
                full = f"{name}::{m.findtext('name')}".replace(" ", "")
                out[kinds[m.get("kind")], full] += 1
                for v in m.findall("enumvalue"):
                    out["value", f"{full}::{v.findtext('name')}"] += 1
    return out


def names():
    rule("A. A SECOND OPINION")
    if shutil.which("doxygen") is None:
        print("  skipped: there is no Doxygen here")
        return
    we, they = ours(), doxygens()
    both = we & they
    only_we, only_they = we - they, they - we
    print(f"  names: {sum(we.values())} by our reader, {sum(they.values())} by Doxygen {run('doxygen', '--version').stdout.split()[0]}, {sum(both.values())} by both")
    private = sum(v for (_, n), v in only_they.items() if "detail::" in n)
    friends = sum(v for (_, n), v in only_we.items() if n.endswith("operator=="))
    print(f"  only Doxygen: {sum(only_they.values())}, of which {private} are in a namespace `detail`, which we leave out on purpose")
    print(f"  only we: {sum(only_we.values())}, of which {friends} are friends, which Doxygen has in another drawer")
    check(private == sum(only_they.values()) and friends == sum(only_we.values()), "every difference has a reason")


def before():
    rule("B. THE DAY BEFORE")
    run("git", "worktree", "add", "--detach", f"{TMP}/old", BEFORE)
    shutil.copytree(f"{ROOT}/tools", f"{TMP}/old/tools", ignore=shutil.ignore_patterns("__pycache__"))
    shutil.copytree(f"{ROOT}/demos/first_game", f"{TMP}/old/demos/first_game")
    text = "".join(open(f, encoding="utf-8").read() for f in headers(f"{TMP}/old"))
    lines = text.split("\n")
    comment = sum(ln.lstrip().startswith("//") for ln in lines)
    print(f"  {len(headers(f'{TMP}/old'))} headers, {len(lines)} lines, {comment} of them comments: more than a novel, and no table of contents")
    said = run(sys.executable, "tools/apidoc.py", cwd=f"{TMP}/old").stdout.splitlines()
    silent = [s for s in said if s.endswith("has no comment")]
    dead = [s for s in said if " speaks of " in s]
    print(f"  {len(silent)} types, functions and constants without a word; {len(dead)} comments that speak of what does not exist, for example:")
    for d in dead[:3]:
        print("    " + d.replace("engine/include/engine/", ""))
    check(len(silent) > 30 and len(dead) >= 3 and any("app_config has no comment" in s for s in silent), "and one of them had lost its comment the day before")
    run("git", "worktree", "remove", "--force", f"{TMP}/old")


def noticed():
    rule("C. WOULD IT NOTICE?")
    shutil.copytree(ROOT, f"{TMP}/copy", ignore=lambda d, fs: [f for f in fs if f in (".git", "scratch", "__pycache__", "memory", "state") or f.startswith("build")] if d == ROOT else [])
    base = f"{TMP}/copy/"

    def broken(what, path, old, new, expect):
        with open(base + path, encoding="utf-8") as fh:
            text = fh.read()
        assert text.count(old) >= 1, (path, old)
        with open(base + path, "w", encoding="utf-8") as fh:
            fh.write(text.replace(old, new, 1))
        p = run(sys.executable, "tools/apidoc.py", "--check", cwd=base)
        with open(base + path, "w", encoding="utf-8") as fh:
            fh.write(text)
        hit = next((s for s in p.stdout.splitlines() if expect in s), "")
        check(p.returncode != 0 and hit, f"{what}: {hit.replace('engine/include/engine/', '')[:110]}")

    check(run(sys.executable, "tools/apidoc.py", "--check", cwd=base).returncode == 0, "nothing is changed, and it is content")
    broken("a comment is changed, and the page is not", "engine/include/engine/ui/pick.hpp", "What `pick` has found.", "What `pick` found.", "is old")
    broken("a function without a word", "engine/include/engine/ui/pick.hpp", "class asset_store;\n", "class asset_store;\n\nint pick_twice();\n", "has no comment")
    broken("a name is changed, and the comment that speaks of it is not", "engine/include/engine/ui/gizmo.hpp", "wants it: no window", "wants it, see `gizmo::refresh`: no window", "gizmo has no refresh")
    broken("a page is changed by hand", "docs/api/ui-pick.html", "What ", "That ", "is old")
    broken("the game is changed, and the guide is not", "demos/first_game/main.cpp", "k_rings = 7", "k_rings = 9", "guide.html: is old")


def links():
    rule("D. LINKS")
    pages = {os.path.relpath(p, f"{ROOT}/docs"): open(p, encoding="utf-8").read() for p in glob.glob(f"{ROOT}/docs/api/*.html") + [f"{ROOT}/docs/guide.html"]}
    ids = {p: set(re.findall(r'\sid="([^"]+)"', t)) for p, t in pages.items()}
    n = to_lessons = 0
    dead = []
    for p, t in pages.items():
        twice = [i for i, c in collections.Counter(re.findall(r'\sid="([^"]+)"', t)).items() if c > 1]
        dead += [f"{p}: two places are called {i}" for i in twice]
        for href in re.findall(r'href="([^"]+)"', t):
            if href.startswith("http"):
                continue
            n += 1
            to, _, part = html.unescape(href).partition("#")
            where = os.path.normpath(os.path.join(os.path.dirname(p), to)) if to else p
            to_lessons += where.startswith("lessons/")
            if where in pages:
                if part and part not in ids[where]:
                    dead.append(f"{p}: {href}")
            elif not os.path.exists(f"{ROOT}/docs/{where}"):
                dead.append(f"{p}: {href}")
    print(f"  {n} links in {len(pages)} pages, {to_lessons} of them into the lessons; {len(dead)} lead nowhere")
    for d in dead[:5]:
        print("    " + d)
    check(not dead, "all of them lead to a place that exists")


def cost():
    rule("E. WHAT IT COSTS")
    a = time.perf_counter()
    said = run(sys.executable, "tools/apidoc.py", "--check").stdout.strip()
    t = time.perf_counter() - a
    size = sum(os.path.getsize(p) for p in glob.glob(f"{ROOT}/docs/api/*.html"))
    code = [sum(1 for ln in open(f"{ROOT}/tools/{f}", encoding="utf-8") if ln.strip()) for f in ("cpp_reader.py", "apidoc.py")]
    print(f"  {said}")
    print(f"  {t:.1f} s for everything; {len(glob.glob(f'{ROOT}/docs/api/*.html'))} pages, {size / 1e6:.1f} MB; {code[0]} lines to read and {code[1]} to write")
    check(t < 10, "nobody will be tempted to leave it out")


def guide():
    rule("F. THE GUIDE")
    with open(f"{ROOT}/docs/guide.html", encoding="utf-8") as fh:
        page = fh.read()
    with open(f"{ROOT}/demos/first_game/main.cpp", encoding="utf-8") as fh:
        game = {ln.strip() for ln in fh}
    shown = [html.unescape(ln).strip() for block in re.findall(r'<code class="lang-cpp">(.*?)</code>', page, re.S) for ln in block.split("\n") if ln.strip()]
    whole = [ln for ln in game if ln and not ln.startswith(("//", "#include", "using", "namespace", "}"))]
    print(f"  {len(shown)} lines of code in the guide, out of a program with {len(game)} different ones")
    check(all(ln in game for ln in shown) and len(set(shown)) > 0.9 * len(whole), "each of them is in the program, and nearly all of the program is in the guide")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parts = {"names": names, "before": before, "noticed": noticed, "links": links, "cost": cost, "guide": guide}
    for name in parts:
        ap.add_argument("--" + name, action="store_true")
    ap.add_argument("--build", help="not needed: nothing here is compiled")
    args = ap.parse_args()
    for name, body in parts.items():
        if getattr(args, name) or not any(getattr(args, n) for n in parts):
            body()
    shutil.rmtree(TMP, ignore_errors=True)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return FAILURES != 0


if __name__ == "__main__":
    sys.exit(main())
