#!/usr/bin/env python3
"""scratch/verify_93.py — the measurements behind Lesson 9.3.

Run from the repository root after `cmake --build build` (RelWithDebInfo, Linux or macOS):

    python3 scratch/verify_93.py --races      A  demos/races, and what must be true of it     §3-§7
    python3 scratch/verify_93.py --compiler   B  what the compiler makes of a shared bool     §3
    python3 scratch/verify_93.py --waiting    C  the audio thread, with the lock and without  §6
    python3 scratch/verify_93.py --queue      D  what the queue costs                         §9
    python3 scratch/verify_93.py --broken     E  six ways to break it, and who notices        §10

C wants to give a thread real-time priority, which on Linux means root (or CAP_SYS_NICE).
Without it the numbers are those of an ordinary thread, and it says so. The mixer with the
lock is Lesson 9.2's, from git.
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
BEFORE = "3057e7c"   # the last commit whose mixer had a mutex
CHECKS = FAILURES = 0
JOBS = os.cpu_count() or 2
QUIET = {"SDL_VIDEODRIVER": "dummy", **os.environ, "SDL_AUDIODRIVER": "dummy"}
FLAGS = ["-std=c++20", "-g", "-fno-exceptions", "-fno-rtti", "-ffp-contract=off"]


def check(ok, what):
    global CHECKS, FAILURES
    CHECKS += 1
    FAILURES += not ok
    print(f"  [{'PASS' if ok else 'FAIL'}] {what}", flush=True)


def rule(title):
    print(f"\n{title}\n" + "-" * 78)


def run(cmd, timeout=120, cwd=ROOT):
    try:
        p = subprocess.run(cmd, cwd=cwd, env=QUIET, capture_output=True, text=True, errors="replace", timeout=timeout, stdin=subprocess.DEVNULL)
        return p.returncode, p.stdout + p.stderr
    except subprocess.TimeoutExpired:
        return 124, "timed out"


def must(cmd):
    code, out = run(cmd, 200)
    if code:
        sys.exit(f"verify_93: {' '.join(cmd)[:200]}\n{out[:1200]}")
    return out


def deps(build):
    with open(f"{build}/compile_commands.json", encoding="utf-8") as fh:
        w = next(e["command"] for e in json.load(fh) if e["file"].endswith("engine/src/gfx/gltf.cpp")).split()
    return [a for i, x in enumerate(w) if x == "-isystem" for a in (x, w[i + 1])]


def link_line(build):
    with open(f"{build}/tests/link.txt", encoding="utf-8") as fh:
        return [x for x in fh.read().split("\n")[1].split(";") if x]


# ---- A ---------------------------------------------------------------------------

def races(build):
    rule("§3-§7  WHAT TWO THREADS DO TO EACH OTHER HERE")
    out = must([f"{build}/demos/races"])
    print("\n".join("    " + line for line in out.strip().split("\n")))
    lost = [float(x) for x in re.findall(r"volatile int .*?([\d.]+) %", out)]
    safe = [float(x) for x in re.findall(r"(?:atomic<int>|under a mutex) .*?([\d.]+) %", out)]
    check(lost[0] == 0.0 and min(lost[1:]) > 10.0, "A: two threads adding to a volatile int lose at least a tenth")
    check(max(safe) == 0.0, "A: an atomic and a mutex lose nothing")
    pairs = re.findall(r"release and acquire\s+(\d+)", out)
    check(int(pairs[0]) == 0, "A: with release and acquire there is never a note without its parcel")
    check(int(pairs[1]) > 0, "A: and they do not make two people hear each other")
    check(int(re.search(r"sequentially consistent\s*(\d+)", out).group(1)) == 0, "A: sequential consistency does")
    check(float(re.search(r"([\d.]+) times", out).group(1)) > 2.0, "A: neighbours on one cache line wait for each other")


# ---- B ---------------------------------------------------------------------------

def compiler(build):
    rule("§3  WHAT THE COMPILER MAKES OF A SHARED BOOL")
    with tempfile.TemporaryDirectory(prefix="v93b_") as tmp:
        src, main = f"{tmp}/flag.cpp", f"{tmp}/main.cpp"
        with open(src, "w", encoding="utf-8") as fh:
            fh.write("#include <atomic>\nbool ready; int spins; std::atomic<bool> really_ready; int n;\n"
                     'extern "C" void wait() { while (!ready) {} }\n'
                     'extern "C" void wait_and_count() { while (!ready) { ++spins; } }\n'
                     'extern "C" void wait_atomic() { while (!really_ready.load(std::memory_order_acquire)) {} }\n'
                     'extern "C" void count(int times) { for (int i = 0; i < times; ++i) { ++n; } }\n')
        with open(main, "w", encoding="utf-8") as fh:
            fh.write('#include <atomic>\n#include <chrono>\n#include <cstdio>\n#include <cstdlib>\n#include <thread>\n'
                     'extern bool ready; extern std::atomic<bool> really_ready;\n'
                     'extern "C" void wait(); extern "C" void wait_and_count(); extern "C" void wait_atomic();\n'
                     "int main(int, char** argv) { void (*f[])() = {wait, wait_and_count, wait_atomic}; std::atomic<int> back{0};\n"
                     "  std::thread t([&] { f[std::atoi(argv[1])](); back = 1; }); t.detach();\n"
                     "  const auto nap = [](int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); };\n"
                     '  nap(200); if (back) { std::puts("did not wait"); std::fflush(stdout); std::_Exit(0); }\n'
                     '  ready = true; really_ready = true; nap(500); std::puts(back ? "waited" : "is waiting still"); std::fflush(stdout); std::_Exit(0); }\n')
        for cxx in ("g++", "clang++"):
            if not shutil.which(cxx):
                continue
            text = must([cxx, "-std=c++20", "-O2", "-S", "-fno-asynchronous-unwind-tables", src, "-o", "-"])
            must([cxx, "-std=c++20", "-O2", src, main, "-o", f"{tmp}/{cxx}", "-lpthread"])
            said = [must([f"{tmp}/{cxx}", str(k)]).strip() for k in range(3)]
            for k, name in enumerate(("wait", "wait_and_count", "wait_atomic", "count")):
                m = re.search(rf"^_?{name}:.*?\n(.*?)(?:\n\s*\.size|\n\.?Lfunc_end|\n\s*\.cfi_endproc)", text, re.S | re.M)
                code = [x.split("#")[0].strip().replace("\t", " ") for x in m.group(1).split("\n")]
                code = [x for x in code if x and not re.match(r"\.(p2align|cfi|loc|LF|Lfunc)|endbr64", x)]
                print(f"    {cxx:8s} {name:15s} {said[k] if k < 3 else '':18s} {'; '.join(code)}")
            check(said[0] != "waited" and said[1] != "waited", f"B: {cxx}: neither loop on a plain bool waits for it")
            check(said[2] == "waited", f"B: {cxx}: the atomic one does")


# ---- C ---------------------------------------------------------------------------

WAITING = r"""
#include <engine/audio/mixer.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#include <pthread.h>
using clk = std::chrono::steady_clock;
using namespace engine::audio;
int main(int argc, char** argv)
{
    const bool game = argc > 1 && std::atoi(argv[1]) != 0;
    const double seconds = argc > 2 ? std::atof(argv[2]) : 10.0;
    mixer mx;
    mixer_config c;
    c.freq = 48000;
    c.buffer_frames = 256;
    (void)mx.open_offline(c);
    sound s;
    s.freq = 48000;
    s.channels = 1;
    s.samples.assign(48000, 0.01f);
    std::vector<voice_id> v;
    for (int i = 0; i < 32; ++i) { v.push_back(mx.play(s, {.gain = 0.5f, .loops = true})); }
    std::atomic<bool> run{true};
    bool real_time = false;
    std::vector<double> us;
    us.reserve(1 << 20);
    std::vector<std::thread> others;   // eight programs that would like the processor
    for (int i = 0; i < 8; ++i) { others.emplace_back([&] { while (run.load(std::memory_order_relaxed)) {} }); }
    std::thread audio([&] {
        sched_param p{};
        p.sched_priority = 50;
        real_time = pthread_setschedparam(pthread_self(), SCHED_FIFO, &p) == 0;
        std::vector<float> out(512);
        auto next = clk::now();
        while (run.load(std::memory_order_relaxed))
        {
            next += std::chrono::nanoseconds(256ll * 1000000000 / 48000);
            std::this_thread::sleep_until(next);
            const auto a = clk::now();
            mx.mix_into(out.data(), 256);
            us.push_back(std::chrono::duration<double, std::micro>(clk::now() - a).count());
        }
    });
    const auto end = clk::now() + std::chrono::duration<double>(seconds);
    long calls = 0;
    float g = 0.0f;
    while (clk::now() < end)
    {
        if (!game) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); continue; }
        for (const voice_id id : v) { g = g > 1.0f ? 0.0f : g + 0.001f; calls += mx.set_gain(id, {g, g}); }
    }
    run = false;
    audio.join();
    for (auto& t : others) { t.join(); }
    std::sort(us.begin(), us.end());
    const auto at = [&](double f) { return us[std::min(us.size() - 1, static_cast<std::size_t>(f * static_cast<double>(us.size())))]; };
    const auto late = us.end() - std::upper_bound(us.begin(), us.end(), 256e6 / 48000.0);
    std::printf("%d %zu %ld %.1f %.1f %.1f %.1f %ld\n", real_time, us.size(), calls, at(0.5), at(0.99), at(0.999), us.back(), static_cast<long>(late));
}
"""


def waiting(build):
    rule("§6  HOW LONG THE AUDIO THREAD TAKES OVER A BUFFER")
    with tempfile.TemporaryDirectory(prefix="v93c_") as tmp:
        with open(f"{tmp}/w.cpp", "w", encoding="utf-8") as fh:
            fh.write(WAITING)
        exe = {}
        for name in ("lock", "queue"):
            tree = ROOT
            if name == "lock":
                tree = f"{tmp}/before"
                for f in ("engine/include/engine/audio/mixer.hpp", "engine/src/audio/mixer.cpp"):
                    os.makedirs(os.path.dirname(f"{tree}/{f}"), exist_ok=True)
                    with open(f"{tree}/{f}", "w", encoding="utf-8") as fh:
                        fh.write(must(["git", "show", f"{BEFORE}:{f}"]))
            exe[name] = f"{tmp}/{name}"
            must(["c++", *FLAGS, "-O2", f"-I{tree}/engine/include", f"-I{ROOT}/engine/include", *deps(build), f"{tmp}/w.cpp",
                  f"{tree}/engine/src/audio/mixer.cpp", *link_line(build), "-o", exe[name]])
        print("    256 frames, which have to be ready every 5,333 us; 32 voices; 8 other programs on every core")
        print("                          half    99 %   99.9 %   worst   late")
        rows = {}
        for name, game in (("lock", 0), ("lock", 1), ("queue", 0), ("queue", 1)):
            out = must([exe[name], str(game), "10"]).split()
            rows[name, game] = [float(x) for x in out]
            fifo, n, _, half, p99, p999, worst, late = rows[name, game]
            print(f"    {'the lock' if name == 'lock' else 'the queue':10s}{'under fire' if game else 'left alone':12s}{half:7.1f} {p99:8.1f} {p999:8.1f} {worst:8.1f}"
                  f"   {int(late)} of {int(n)}" + ("" if fifo else "   (not real-time: run as root)"), flush=True)
        check(rows["queue", 1][7] == 0, "C: with the queue no buffer is late, whatever the main thread does")
        if rows["lock", 1][0]:
            check(rows["lock", 1][7] > 0, "C: with the lock some are")


# ---- D ---------------------------------------------------------------------------

QUEUE = r"""
#include <engine/core/spsc_queue.hpp>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>
using namespace engine;
struct item { double v[6] = {}; };
template <std::size_t Apart, bool Remember> struct plain_queue   // the same, without its two refinements
{
    std::vector<item> ring = std::vector<item>(1024);
    alignas(Apart) std::atomic<std::size_t> tail{0};
    std::size_t head_seen = 0;
    alignas(Apart) std::atomic<std::size_t> head{0};
    std::size_t tail_seen = 0;
    bool push(const item& i)
    {
        const std::size_t t = tail.load(std::memory_order_relaxed);
        if (!Remember || t - head_seen == 1024) { head_seen = head.load(std::memory_order_acquire); }
        if (t - head_seen == 1024) { return false; }
        ring[t & 1023] = i; tail.store(t + 1, std::memory_order_release); return true;
    }
    bool pop(item& o)
    {
        const std::size_t h = head.load(std::memory_order_relaxed);
        if (!Remember || h == tail_seen) { tail_seen = tail.load(std::memory_order_acquire); }
        if (h == tail_seen) { return false; }
        o = ring[h & 1023]; head.store(h + 1, std::memory_order_release); return true;
    }
};
struct locked_queue
{
    std::mutex m; std::deque<item> q;
    bool push(const item& i) { const std::scoped_lock l(m); if (q.size() == 1024) { return false; } q.push_back(i); return true; }
    bool pop(item& o) { const std::scoped_lock l(m); if (q.empty()) { return false; } o = q.front(); q.pop_front(); return true; }
};
template <class Q> double time_of(Q& q)
{
    constexpr int n = 3000000;
    double sum = 0.0;
    const auto a = std::chrono::steady_clock::now();
    std::thread t([&] { item i; for (int k = 0; k < n;) { if (q.pop(i)) { sum += i.v[0]; ++k; } } });
    item i;
    for (int k = 0; k < n;) { i.v[0] = k; k += q.push(i) ? 1 : 0; }
    t.join();
    const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - a).count() / n;
    return sum == 0.5 * n * (n - 1.0) ? ns : -1.0;
}
int main()
{
    double best[4] = {1e9, 1e9, 1e9, 1e9};
    for (int k = 0; k < 5; ++k)
    {
        auto a = std::make_unique<spsc_queue<item>>(1024);
        auto b = std::make_unique<plain_queue<128, false>>();
        auto c = std::make_unique<plain_queue<8, false>>();
        auto d = std::make_unique<locked_queue>();
        best[0] = std::min(best[0], time_of(*a)); best[1] = std::min(best[1], time_of(*b));
        best[2] = std::min(best[2], time_of(*c)); best[3] = std::min(best[3], time_of(*d));
    }
    std::printf("%.1f %.1f %.1f %.1f\n", best[0], best[1], best[2], best[3]);
}
"""


def queue(build):
    rule("§9  WHAT THE QUEUE COSTS: THREE MILLION ITEMS OF 48 BYTES, BEST OF FIVE")
    with tempfile.TemporaryDirectory(prefix="v93d_") as tmp:
        with open(f"{tmp}/q.cpp", "w", encoding="utf-8") as fh:
            fh.write("#include <algorithm>\n#include <memory>\n" + QUEUE)
        must(["c++", *FLAGS, "-O2", f"-I{ROOT}/engine/include", f"{tmp}/q.cpp", "-o", f"{tmp}/q", "-lpthread"])
        ns = [float(x) for x in must([f"{tmp}/q"]).split()]
    for what, t in zip(("spsc_queue", "...without remembering the other's index", "...nor keeping the two apart", "a deque under a mutex"), ns):
        print(f"    {what:42s} {t:6.1f} ns an item")
    check(min(ns) > 0, "D: every item arrived, once")
    check(ns[0] < ns[3], "D: and the queue is quicker than the lock")


# ---- E ---------------------------------------------------------------------------

MIXER, SPSC, IDS = "engine/src/audio/mixer.cpp", "engine/include/engine/core/spsc_queue.hpp", "engine/include/engine/ecs/registry.hpp"
BROKEN = [
    ("the tail is stored relaxed", SPSC, "tail_.store(tail + 1, std::memory_order_release);", "tail_.store(tail + 1, std::memory_order_relaxed);"),
    ("the news goes out before the item", SPSC,
     "        ring_[tail & mask_] = item;\n        tail_.store(tail + 1, std::memory_order_release);   // the item first, then the news of it\n",
     "        tail_.store(tail + 1, std::memory_order_release);\n        ring_[tail & mask_] = item;\n"),
    ("component ids from a plain counter", IDS,
     "[[nodiscard]] inline std::atomic<component_id>& component_id_counter()\n{\n    static std::atomic<component_id> next{0};",
     "[[nodiscard]] inline component_id& component_id_counter()\n{\n    static component_id next = 0;"),
    ("stop_sound does not wait", MIXER, "while (mixes.load(std::memory_order_acquire) == now) { std::this_thread::yield(); }", ""),
    ("stop_sound reads, and does not add zero", MIXER, "mixes.fetch_add(0, std::memory_order_acq_rel)", "mixes.load(std::memory_order_acquire)"),
    ("nothing", MIXER, "#include <engine/audio/mixer.hpp>\n", "#include <engine/audio/mixer.hpp>\n"),
]


def broken(build):
    rule("§10  FIVE WAYS TO BREAK IT, AND WHO NOTICES")
    if not shutil.which("clang++"):
        print("    clang++ is needed for ThreadSanitizer")
        return
    inc = deps(build)
    with tempfile.TemporaryDirectory(prefix="v93e_") as tmp:
        needed = [MIXER, "engine/src/audio/sound.cpp", "engine/src/audio/spatial.cpp", "engine/src/core/log.cpp"]
        needed += [os.path.join(d, f)[len(ROOT) + 1:] for sub in ("phys", "gfx") for d, _, fs in os.walk(f"{ROOT}/engine/src/{sub}")
                   for f in fs if f.endswith(".cpp") and not f.startswith("gpu")]
        tests = ["tests/unit/threads.cpp", "tests/unit/main.cpp"]

        def compile_one(job):
            src, out, extra, first = job
            must(["clang++", *FLAGS, *extra, *first, f"-I{ROOT}/engine/include", f"-I{ROOT}/tests/unit", *inc, "-c", src, "-o", out])
            return out
        with ThreadPoolExecutor(JOBS) as pool:
            tsan = ["-O1", "-fsanitize=thread"]
            base = list(pool.map(compile_one, [(f"{ROOT}/{s}", f"{tmp}/{s.replace('/', '_')}.o", tsan, []) for s in needed if s != MIXER]))

            def variant(k):
                what, path, old, new = BROKEN[k]
                with open(f"{ROOT}/{path}", encoding="utf-8") as fh:
                    text = fh.read()
                if text.count(old) != 1:
                    sys.exit(f"verify_93: cannot break '{what}': the text has changed")
                here = f"{tmp}/{k}"
                os.makedirs(os.path.dirname(f"{here}/{path}"))
                with open(f"{here}/{path}", "w", encoding="utf-8") as fh:
                    fh.write(text.replace(old, new))
                first = [f"-I{here}/engine/include"]
                mixer = f"{here}/{path}" if path == MIXER else f"{ROOT}/{MIXER}"
                exes = []
                for kind, extra, rest in (("plain", ["-O2"], []), ("tsan", tsan, base)):
                    objs = [compile_one((mixer if s == MIXER else f"{ROOT}/{s}", f"{here}/{kind}{i}.o", extra, first)) for i, s in enumerate([MIXER, *tests])]
                    libs = link_line(build)
                    must(["clang++", *FLAGS, *extra, *objs, *rest, *libs, "-o", f"{here}/{kind}"])
                    exes.append(f"{here}/{kind}")
                return what, exes
            built = list(pool.map(variant, range(len(BROKEN))))
        print("                                               the tests fail      ThreadSanitizer reports")
        rows = {}
        for what, (plain, tsan) in built:
            failed = sum(run([plain, "threads"], 60)[0] != 0 for _ in range(20))
            said = run([tsan, "threads"], 60)[1]
            races = len(re.findall("WARNING: ThreadSanitizer: data race", said))
            rows[what] = (failed, races)
            print(f"    {what:42s} {failed:2d} times in 20         {races or 'nothing'}", flush=True)
        check(rows["nothing"] == (0, 0), "E: unbroken, both are quiet")
        check(all(r[1] > 0 for k, r in rows.items() if k not in ("nothing", "stop_sound reads, and does not add zero")), "E: ThreadSanitizer finds every missing order")
        check(rows["stop_sound reads, and does not add zero"][1] == 0, "E: and not the one where every access is atomic")
        if os.uname().machine == "x86_64":
            check(rows["the tail is stored relaxed"][0] == 0, "E: on x86-64 no test can see the relaxed store")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parts = (("races", races), ("compiler", compiler), ("waiting", waiting), ("queue", queue), ("broken", broken))
    for name, _ in parts:
        ap.add_argument(f"--{name}", action="store_true")
    ap.add_argument("--build", default="build")
    args = ap.parse_args()
    build = os.path.abspath(args.build)
    if not os.path.exists(f"{build}/tests/link.txt"):
        sys.exit(f"verify_93: {build} has no tests in it; build the project first")
    for f in [f for name, f in parts if getattr(args, name)] or [f for _, f in parts]:
        f(build)
    print(f"\n{'PASS' if FAILURES == 0 else 'FAIL'}: {CHECKS} checks, {FAILURES} failures")
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
