#!/usr/bin/env python3
"""tests/package.py — is what we would send to somebody complete, and nothing more? Lesson 9.12.

    cmake --build build-ship --target package_world
    python3 tests/package.py build-ship world [--shot] [--glibc 2.36] [--keep DIR]

It unpacks the archive as a person would, somewhere else, in a directory with a space and with letters
that are not in ASCII, and looks at it with the eyes of a computer that has never seen a compiler:

  1  everything is there: program, SDL, assets, shaders, licences, a text for people
  2  nothing is there that is only for us: notes of the build, sources, debug information
  3  every library that it asks for is in the box, or a part of the system
  4  nowhere in it does it say where it was built, or by whom
  5  on Linux: which C library it needs, and that it is not newer than --glibc
  6  it runs, started from another directory, where it may not write anything beside itself.
     With --shot it also has to make a picture; without, "no graphics driver" is an answer,
     if it is in the log

No packages needed, only Python. The files of Windows and macOS are read by hand (3), so there is no
need for the tools of those systems.
"""
import argparse
import os
import pathlib
import re
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
FAILED = 0


def check(ok, what, *details):
    global FAILED
    FAILED += not ok
    print(f"  [{'ok' if ok else 'FAILED'}] {what}", flush=True)
    for d in [] if ok else details:
        print(f"           {d}")


# ---- Which libraries does a program ask for? ------------------------------------------------------

def of_windows(data):
    """The names in the import table of a .exe or .dll, and the subsystem."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    sections, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    head = pe + 24
    subsystem = struct.unpack_from("<H", data, head + 68)[0]
    table = [struct.unpack_from("<IIII", data, head + optional + 40 * i + 8) for i in range(sections)]

    def place(address):
        for size, start, raw, where in table:
            if start <= address < start + max(size, raw):
                return address - start + where
        return None

    names = []
    # Directory 1: libraries that must be there. Directory 13: those that are only looked for when needed.
    for directory, step, at in ((1, 20, 12), (13, 32, 4)):
        entry = place(struct.unpack_from("<I", data, head + 112 + 8 * directory)[0])
        while entry is not None:
            name = struct.unpack_from("<I", data, entry + at)[0]
            if name == 0:
                break
            begin = place(name)
            names.append(data[begin:data.index(b"\0", begin)].decode())
            entry += step
    return names, subsystem


def of_macos(data):
    """The LC_LOAD_DYLIB entries, and the oldest system that it was built for."""
    if struct.unpack_from(">I", data, 0)[0] == 0xCAFEBABE:   # for two processors: look at the first
        data = data[struct.unpack_from(">I", data, 16)[0]:]
    names, oldest, at = [], None, 32
    for _ in range(struct.unpack_from("<I", data, 16)[0]):
        command, size = struct.unpack_from("<II", data, at)
        if command in (0xC, 0x80000018, 0x8000001F):
            begin = at + struct.unpack_from("<I", data, at + 8)[0]
            names.append(data[begin:data.index(b"\0", begin)].decode())
        if command == 0x32:   # LC_BUILD_VERSION
            v = struct.unpack_from("<I", data, at + 12)[0]
            oldest = f"{v >> 16}.{v >> 8 & 255}"
        at += size
    return names, oldest


def of_linux(path):
    said = subprocess.run(["objdump", "-p", path], capture_output=True, text=True, check=True).stdout
    versions = {tuple(map(int, v.split("."))) for v in re.findall(r"GLIBC_([\d.]+)", said)}
    return re.findall(r"NEEDED\s+(\S+)", said), max(versions, default=(0,)), re.findall(r"R(?:UN)?PATH\s+(\S+)", said)


# What every computer has. SDL looks for the rest (windows, sound, Vulkan) when it runs, and can do without.
SYSTEM = {
    "linux": r"lib(c|m|dl|pthread|rt)\.so\.\d|ld-linux.*",
    "macos": r"/usr/lib/.*|/System/Library/.*",
    "windows": r"(kernel32|user32|gdi32|winmm|imm32|ole32|oleaut32|version|setupapi|shell32|advapi32|cfgmgr32|uuid|dxgi|d3d\w+"
               r"|api-ms-win-[\w-]+|ucrtbase|ws2_32|hid|rpcrt4|shcore|uxtheme|dwmapi)\.dll",
}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("build")
    ap.add_argument("program")
    ap.add_argument("--shot", action="store_true", help="there is a graphics driver, so it must make a picture")
    ap.add_argument("--keep", metavar="DIR", help="copy the log and the picture there")
    ap.add_argument("--glibc", help="no newer C library than this one")
    args = ap.parse_args()

    system = "windows" if os.name == "nt" else "macos" if sys.platform == "darwin" else "linux"
    found = [p for p in pathlib.Path(args.build, "packages").glob("*-*-" + system + "-*") if p.suffix in (".zip", ".gz") and "-symbols." not in p.name
             and p.name.split("-")[0].lower() == args.program]
    if len(found) != 1:
        sys.exit(f"package: expected one archive of {args.program} in {args.build}/packages, and found {[p.name for p in found]}")
    archive = found[0].resolve()
    title = archive.name.split("-")[0]                # "World", and that is also its directory for what it writes
    print(f"{archive.name}: {archive.stat().st_size / 1e6:.1f} MB")

    room = pathlib.Path(tempfile.mkdtemp(prefix="package_")).resolve()
    there = room / "Zwölf Dörfer"
    there.mkdir()
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as z:
            for i in z.infolist():   # Python forgets who may be run
                where = pathlib.Path(z.extract(i, there))
                if i.external_attr >> 16:
                    where.chmod(i.external_attr >> 16 & 0o777)
    else:
        with tarfile.open(archive) as t:
            t.extractall(there, filter="data") if hasattr(tarfile, "data_filter") else t.extractall(there)
    tops = list(there.iterdir())
    check(len(tops) == 1 and tops[0].is_dir(), "it unpacks into one directory, and not all over the place", tops)
    box = tops[0]
    files = sorted(p for p in box.rglob("*") if p.is_file())
    names = {p.relative_to(box).as_posix() for p in files}

    apps = list(box.glob("*.app"))
    data = apps[0] / "Contents/Resources" if apps else box
    programs = apps[0] / "Contents/MacOS" if apps else box
    program = programs / (args.program + (".exe" if system == "windows" else ""))

    # 1, 2
    check(program.is_file() and (system == "windows" or program.stat().st_mode & stat.S_IXUSR), "the program is there and may be run", *sorted(names)[:20])
    check((data / "assets").is_dir() and any((data / "shaders").glob("*.json")) and (box / "README.txt").is_file(), "assets, shaders, and a text for people")
    kinds = {p.suffix for p in (data / "shaders").iterdir()}
    check(kinds == {"linux": {".spv", ".json"}, "macos": {".msl", ".json"}, "windows": {".dxil", ".spv", ".json"}}[system], "only the shaders that this system reads", kinds)
    licenses = {p.stem for p in (data / "licenses").glob("*.txt")}
    check({"SDL3", "stb", "DearImGui", "cgltf", "Karla", "engine"} <= licenses, "the licence of everybody whose work is in it", licenses)
    ours = [n for n in names if re.search(r"build_tree|\.(hlsl|cpp|hpp|h|cmake|py|debug|pdb|lib|a|ppm|stamp)$|\.unsaved|\.git", n)]
    check(not ours, "nothing that is only for us", *ours[:10])

    # 3, 4, 5
    beside = {p.name.lower() for p in files}
    binaries = [p for p in files if p == program or re.search(r"\.(dll|dylib)$|\.so(\.|$)", p.name)]
    newest = (0,)
    for b in binaries:
        content = b.read_bytes()
        if system == "windows":
            needs, subsystem = of_windows(content)
            if b == program:
                check(subsystem == 2, "no black window beside ours", f"subsystem {subsystem}")
        elif system == "macos":
            needs, oldest = of_macos(content)
            print(f"           {b.name}: for macOS {oldest} and newer")
            needs = [n for n in needs if pathlib.PurePosixPath(n).name != b.name]
        else:
            needs, version, runpath = of_linux(b)
            newest = max(newest, version)
            check(b != program or runpath == ["$ORIGIN"], "it looks for libraries where it lies", runpath)
            check(b".debug_info" not in content, f"{b.name}: no debug information")
        strangers = [n for n in needs if not re.fullmatch(SYSTEM[system], n, re.IGNORECASE) and pathlib.PurePosixPath(n).name.lower() not in beside]
        check(not strangers, f"{b.name}: every library is in the box or a part of the system", *strangers)
    if system == "linux":
        text = ".".join(map(str, newest))
        check(args.glibc is None or newest <= tuple(map(int, args.glibc.split("."))), f"it needs glibc {text}" + (f", and may need {args.glibc}" if args.glibc else ""))

    secrets = {str(ROOT), str(pathlib.Path(args.build).resolve()), str(pathlib.Path.home())}
    secrets |= {s.replace("\\", "/") for s in secrets}
    told = [f"{p.relative_to(box)}: {s}" for p in files for s in secrets if len(s) > 5 and (s.encode() in p.read_bytes() or s.encode("utf-16-le") in p.read_bytes())]
    check(not told, "nowhere does it say where it was built", *told[:10])

    # 6
    home = room / "home"
    home.mkdir()
    keep = {k: v for k, v in os.environ.items() if k in ("SYSTEMROOT", "WINDIR", "TEMP", "TMP", "PATH", "VK_ICD_FILENAMES", "DISPLAY", "SDL_VIDEODRIVER")}
    env = {**keep, "HOME": str(home), "XDG_DATA_HOME": str(home), "SDL_AUDIODRIVER": "dummy"}
    writes = home / title
    if system != "linux":   # these ask the system who they run for, and not the environment
        writes = pathlib.Path(os.environ["APPDATA"], title) if system == "windows" else pathlib.Path.home() / "Library/Application Support" / title
        env = {**os.environ, "SDL_AUDIODRIVER": "dummy"}
        (writes / "log.txt").unlink(missing_ok=True)
    for p in [box, *box.rglob("*")]:
        p.chmod(p.stat().st_mode & ~(stat.S_IWUSR | stat.S_IWGRP | stat.S_IWOTH))
    picture = room / "picture.ppm"
    run = subprocess.run([program, "--shot", picture], cwd=home, env=env, capture_output=True, timeout=300)
    log = (writes / "log.txt").read_text(encoding="utf-8", errors="replace") if (writes / "log.txt").is_file() else ""
    check(bool(log), "it keeps a log, although it lies where it may not write", run.stdout[-500:], run.stderr[-500:])
    made = picture.is_file() and picture.stat().st_size > 1_000_000
    driver = args.shot or "no graphics driver" not in log
    check(run.returncode == 0 and made if driver else run.returncode != 0,
          "it makes a picture" if driver else "there is no graphics driver here, and it says so", f"exit {run.returncode}", *log.splitlines()[-6:], run.stderr[-500:])
    print("           " + next((ln for ln in log.splitlines() if " gpu: " in ln and ", driver " in ln), "(no card)"))
    if args.keep:
        keep_in = pathlib.Path(args.keep)
        keep_in.mkdir(parents=True, exist_ok=True)
        (keep_in / f"{args.program}-{system}.log.txt").write_text(log, encoding="utf-8")
        if made:
            shutil.copy(picture, keep_in / f"{args.program}-{system}.ppm")

    for p in [box, *box.rglob("*")]:
        p.chmod(p.stat().st_mode | stat.S_IWUSR)
    shutil.rmtree(room, ignore_errors=True)
    print("package: " + ("ready to go" if FAILED == 0 else f"{FAILED} thing(s) to put right"))
    return FAILED != 0


if __name__ == "__main__":
    sys.exit(main())
