#!/usr/bin/env python3
"""scratch/figs_93.py — Lesson 9.3's diagrams.

Same rules as 5.1-9.2's: computed coordinates, no fill on <text>, filenames in page order,
legends outside the plot, literal Unicode. Numbers are transcribed from scratch/verify_93.log.

THE COLOUR RULE, as this lesson reads it:
  BLUE  = one thread (the main one)     AMBER = the other (the audio one)
  GREEN = in order, on time             RED   = lost, late, or neither heard
  GREY  = memory, and everything else
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from figs_510 import svg, box, hollow, label, AMBER, BLUE, GREEN, RED, GREY   # noqa: E402
from figs_610 import cline                                                    # noqa: E402
from figs_71 import cmarker, carrow                                           # noqa: E402
from figs_813 import para                                                     # noqa: E402

OUT = "scratch"


def write(name, text):
    with open(os.path.join(OUT, name), "w") as fh:
        fh.write(text)
    print(f"{name}: {len(text)} bytes")


def step(b, x, y, w, text, colour, mono=True):
    b.append(box(x, y, w, 22, colour, opacity=0.22))
    b.append(label(x + w / 2, y + 15, text, cls="xs mono" if mono else "xs"))


def fig1():
    """Three steps (§3.1)."""
    uid, b = "p1", [cmarker("p1", "grey", GREY)]
    for side, (title, rows, end, colour) in enumerate((
            ("one after the other: right", [("b", "read 7"), ("b", "add 1"), ("b", "write 8"), ("a", "read 8"), ("a", "add 1"), ("a", "write 9")], "9", GREEN),
            ("a little closer together: one is lost", [("b", "read 7"), ("a", "read 7"), ("b", "add 1"), ("a", "add 1"), ("b", "write 8"), ("a", "write 8")], "8", RED))):
        x0 = 26 + side * 488
        b.append(label(x0, 26, title, cls="sm", anchor="start"))
        b.append(label(x0 + 60, 50, "thread one", cls="xs muted"))
        b.append(label(x0 + 220, 50, "thread two", cls="xs muted"))
        b.append(label(x0 + 366, 50, "the number", cls="xs muted"))
        y = 60
        value = "7"
        for n, (who, text) in enumerate(rows):
            step(b, x0 if who == "b" else x0 + 160, y, 120, text, BLUE if who == "b" else AMBER)
            if text.startswith("write"):
                value = text.split()[1]
                b.append(carrow(x0 + (122 if who == "b" else 282), y + 11, x0 + 338, y + 11, uid, "grey", GREY, 1.1))
            if n == len(rows) - 1:
                b.append(box(x0 + 344, y, 44, 22, colour, opacity=0.25))
            b.append(label(x0 + 366, y + 15, value, cls="xs mono"))
            y += 27
        assert value == end
    return svg(uid, 980, 60 + 6 * 27 + 12, "Adding one is three steps",
               "Two timelines. On the left thread one reads 7, adds one and writes 8, and then thread two reads 8 and writes 9. On "
               "the right both read 7 before either writes, both write 8, and one addition is lost.", b)


def fig2():
    """What the processor does (§3.3)."""
    uid, b = "p2", [cmarker("p2", "blue", BLUE), cmarker("p2", "amber", AMBER), cmarker("p2", "grey", GREY)]
    for k, (name, colour, mk, wrote, reads) in enumerate((("core one", BLUE, "blue", "mine = 1", "yours?"), ("core two", AMBER, "amber", "yours = 1", "mine?"))):
        x = 40 + k * 300
        b.append(box(x, 40, 240, 34, colour, opacity=0.2))
        b.append(label(x + 120, 61, name, cls="sm"))
        b.append(hollow(x, 104, 104, 58, colour))
        b.append(label(x + 52, 124, "still on its way", cls="xs muted"))
        b.append(label(x + 52, 146, wrote, cls="xs mono"))
        b.append(carrow(x + 52, 76, x + 52, 101, uid, mk, colour, 1.5))
        b.append(carrow(x + 52, 164, x + 52, 203, uid, "grey", GREY, 1.2, dash="4 3"))
        b.append(carrow(x + 190, 203, x + 190, 77, uid, mk, colour, 1.5))
        b.append(label(x + 182, 146, f"{reads} 0", cls="xs mono", anchor="end"))
    b.append(box(40, 206, 540, 34, GREY, opacity=0.16))
    b.append(label(310, 227, "memory, as everybody else sees it:   mine = 0    yours = 0", cls="xs mono"))
    b.append(label(660, 34, "how often neither hears, in a million", cls="sm", anchor="start"))
    top = math.log10(1e6)
    for i, (what, n, colour) in enumerate((("relaxed", 99564, RED), ("release, acquire", 180974, RED), ("sequentially consistent", 0, GREEN))):
        y = 62 + i * 58
        b.append(label(660, y, what, cls="xs", anchor="start"))
        b.append(label(948, y, f"{n:,}", cls="xs mono", anchor="end"))
        if n:
            b.append(box(660, y + 7, 288 * math.log10(n) / top, 14, colour, opacity=0.5))
        else:
            b.append(hollow(660, y + 7, 288, 14, colour, dash="4 3"))
    b.append(label(660, 236, "a logarithmic scale", cls="xs muted", anchor="start"))
    return svg(uid, 980, 256, "A write takes time to arrive",
               "Two processor cores above a bar of memory. Each has written 1 to its own variable, and the write is still in a "
               "buffer on its way out. Each then reads the other's variable from memory and finds 0. Right: measured counts, "
               "100 thousand and 181 thousand in a million for relaxed and for release and acquire, and none for sequential "
               "consistency.", b)


def fig3():
    """Happens-before (§4)."""
    uid, b = "p3", [cmarker("p3", "blue", BLUE), cmarker("p3", "amber", AMBER), cmarker("p3", "green", GREEN)]
    b.append(label(26, 26, "main thread", cls="sm", anchor="start"))
    b.append(label(560, 26, "audio thread", cls="sm", anchor="start"))
    left = ["voice.gain = 0.3", "voice.step = 1.0", "tail.store(8, release)", "voice2.gain = 0.9"]
    right = ["tail.load(acquire) → 8", "read voice.gain", "read voice.step"]
    for i, t in enumerate(left):
        step(b, 26, 40 + i * 40, 240, t, BLUE)
        if i:
            b.append(carrow(146, 40 + i * 40 - 17, 146, 40 + i * 40 - 1, uid, "blue", BLUE, 1.4))
    for i, t in enumerate(right):
        step(b, 560, 120 + i * 40, 240, t, AMBER)
        if i:
            b.append(carrow(680, 120 + i * 40 - 17, 680, 120 + i * 40 - 1, uid, "amber", AMBER, 1.4))
    b.append(carrow(268, 131, 556, 131, uid, "green", GREEN, 2.2))
    b.append(label(412, 122, "sees the 8, so sees everything before it", cls="xs"))
    t, _ = para(300, 160, "Nothing orders this last one against the reads on the right. If it touches the same memory, it is a race.", 40)
    b += t
    b.append(cline(268, 171, 292, 171, GREY, 1, dash="3 3"))
    return svg(uid, 840, 240, "One arrow between two threads",
               "Two columns of steps. The main thread writes a voice's gain and step and then stores the tail with release order. An "
               "arrow crosses to the audio thread, which loads the tail with acquire order and then reads the gain and the step. "
               "A write after the store has no arrow to the other side.", b)


def fig4():
    """The audio thread's deadline (§6)."""
    uid, b = "p4", [cmarker("p4", "red", RED), cmarker("p4", "grey", GREY)]
    # --- left: a timeline of the inversion
    b.append(label(26, 26, "how the most urgent thread waits for the least", cls="sm", anchor="start"))
    names = [("audio (urgent)", AMBER), ("main", BLUE), ("eight others", GREY)]
    for i, (n, _) in enumerate(names):
        b.append(label(26, 62 + i * 44, n, cls="xs", anchor="start"))
        b.append(cline(116, 68 + i * 44, 520, 68 + i * 44, GREY, 0.5))
    b.append(box(120, 90, 60, 20, BLUE, opacity=0.35))
    b.append(box(146, 94, 34, 12, RED, opacity=0.6))
    b.append(box(180, 134, 250, 20, GREY, opacity=0.35))
    b.append(box(430, 90, 26, 20, BLUE, opacity=0.35))
    b.append(box(430, 94, 14, 12, RED, opacity=0.6))
    b.append(hollow(230, 46, 214, 20, RED, dash="4 3"))
    b.append(box(446, 46, 40, 20, AMBER, opacity=0.4))
    b.append(label(337, 60, "waits for the lock", cls="xs"))
    b.append(label(305, 148, "their turn on the processor", cls="xs"))
    b.append(box(120, 176, 12, 12, RED, opacity=0.6))
    b.append(label(138, 186, "holding the lock. Main was stopped while it did.", cls="xs", anchor="start"))
    # --- right: measured
    b.append(label(566, 26, "1,875 buffers of 256 frames, in microseconds", cls="sm", anchor="start"))
    x0, x1 = 640, 948

    def at(us):
        return x0 + (x1 - x0) * (math.log10(us) - 1) / (math.log10(20000) - 1)
    for us, t in ((10, "10"), (100, "100"), (1000, "1,000"), (10000, "10,000")):
        b.append(cline(at(us), 44, at(us), 178, GREY, 0.4))
        b.append(label(at(us), 194, t, cls="xs mono muted"))
    b.append(cline(at(5333), 40, at(5333), 178, RED, 1.6))
    b.append(label(at(5333), 36, "deadline", cls="xs"))
    rows = [("the lock", (19.5, 9302.1, 16001.3), RED, "125 late"), ("the queue", (21.0, 70.0, 207.9), GREEN, "none late")]
    for i, (n, (half, p99, worst), colour, late) in enumerate(rows):
        y = 74 + i * 62
        b.append(label(566, y + 4, n, cls="xs", anchor="start"))
        b.append(cline(at(half), y, at(worst), y, colour, 2.4))
        for v, r in ((half, 5), (p99, 5), (worst, 5)):
            b.append(f'<circle cx="{at(v):.1f}" cy="{y}" r="{r}" fill="{colour}"/>')
        b.append(label(646, y + 24, late, cls="xs mono", anchor="start"))
    b.append(label(566, 214, "dots: half the buffers, 99 in 100, and the worst", cls="xs muted", anchor="start"))
    return svg(uid, 980, 228, "Priority inversion, and what it costs",
               "Left, a timeline. The main thread takes the lock and is then stopped by the operating system so that other threads "
               "may run. The urgent audio thread wakes and waits for the lock until the main thread runs again. Right, on a "
               "logarithmic axis with the deadline at 5,333 microseconds: with the lock, half the buffers take 20, 99 in 100 "
               "under 9,302 and the worst 16,001. With the queue 21, 70 and 208.", b)


def fig5():
    """Who owns what in the mixer (§9)."""
    uid, b = "p5", [cmarker("p5", "blue", BLUE), cmarker("p5", "amber", AMBER)]
    b.append(box(26, 40, 250, 190, BLUE, opacity=0.1))
    b.append(label(151, 28, "the main thread's", cls="sm"))
    b.append(box(704, 40, 250, 190, AMBER, opacity=0.12))
    b.append(label(829, 28, "the audio thread's", cls="sm"))
    b.append(label(490, 28, "between them", cls="sm"))
    for i, (t, s) in enumerate((("pool<voice>", "which ids are good"), ("src", "which sound it was"), ("stopping", "we asked"))):
        b.append(hollow(42, 58 + i * 54, 218, 42, BLUE))
        b.append(label(54, 76 + i * 54, t, cls="xs mono", anchor="start"))
        b.append(label(54, 91 + i * 54, s, cls="xs muted", anchor="start"))
    for i, (t, s) in enumerate((("channels[64]", "cursor, step, gains"), ("scratch", "the buffer it fills"), ("the samples", "of whatever it is playing"))):
        b.append(hollow(720, 58 + i * 54, 218, 42, AMBER))
        b.append(label(732, 76 + i * 54, t, cls="xs mono", anchor="start"))
        b.append(label(732, 91 + i * 54, s, cls="xs muted", anchor="start"))
    # the ring
    for i in range(8):
        full = 2 <= i <= 5
        x = 350 + i * 36
        b.append(box(x, 58, 32, 30, GREEN if full else GREY, opacity=0.45 if full else 0.12))
        if full:
            b.append(label(x + 16, 77, ("start", "gains", "gains", "stop")[i - 2], cls="xs"))
    b.append(label(350 + 2 * 36 + 16, 106, "head", cls="xs mono"))
    b.append(label(350 + 6 * 36 + 16, 106, "tail", cls="xs mono"))
    b.append(carrow(278, 73, 345, 73, uid, "blue", BLUE, 1.8))
    b.append(carrow(640, 73, 700, 73, uid, "amber", AMBER, 1.8))
    b.append(hollow(350, 134, 284, 30, AMBER))
    b.append(label(492, 153, "ended[slot]: which voice was the last there", cls="xs"))
    b.append(carrow(700, 149, 638, 149, uid, "amber", AMBER, 1.8))
    b.append(carrow(346, 149, 281, 149, uid, "blue", BLUE, 1.8))
    b.append(hollow(350, 188, 284, 30, GREY))
    b.append(label(492, 207, "mixes: odd while one is running", cls="xs"))
    b.append(carrow(700, 203, 638, 203, uid, "amber", AMBER, 1.8))
    b.append(carrow(281, 203, 346, 203, uid, "blue", BLUE, 1.8))
    return svg(uid, 980, 246, "Who owns what in the mixer",
               "Three columns. The main thread owns the table of voices. The audio thread owns the channels, the scratch buffer and "
               "the samples being played. Between them are a queue of commands going right, an array saying which voices have "
               "ended going left, and a counter of mixes that both add to.", b)


def fig6():
    """Who notices (§10)."""
    uid, b = "p6", []
    rows = [("the tail is stored relaxed", 0, "37"), ("the news goes out before the item", 20, "38"), ("component ids from a plain counter", 11, "2"),
            ("stop_sound does not wait", 20, "2"), ("stop_sound reads, and does not add zero", 8, None), ("nothing broken", 0, None)]
    b.append(label(26, 26, "what was broken", cls="xs mono muted", anchor="start"))
    b.append(label(330, 26, "twenty runs of the tests: red ones failed", cls="xs mono muted", anchor="start"))
    b.append(label(944, 26, "one run under ThreadSanitizer", cls="xs mono muted", anchor="end"))
    for i, (what, failed, races) in enumerate(rows):
        y = 40 + i * 30
        b.append(cline(26, y, 944, y, GREY, 0.5))
        b.append(label(26, y + 20, what, cls="xs", anchor="start"))
        for k in range(20):
            b.append(box(330 + k * 17, y + 8, 13, 15, RED if k < failed else GREEN, opacity=0.6 if k < failed else 0.3))
        b.append(label(944, y + 20, f"{races} races" if races else "nothing", cls="xs mono", anchor="end"))
    return svg(uid, 970, 40 + 6 * 30 + 6, "Tests need luck, and the sanitizer needs an order to be missing",
               "A table of six rows. For each of five ways to break the code, twenty small squares show how many of twenty test runs "
               "failed: 0, 20, 11, 20 and 8. ThreadSanitizer reports 37, 38, 2 and 2 races for the first four and nothing for the "
               "fifth.", b)


for i, f in enumerate((fig1, fig2, fig3, fig4, fig5, fig6), 1):
    write(f"l93_fig{i}.svg", f())
