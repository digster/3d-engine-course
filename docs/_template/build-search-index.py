#!/usr/bin/env python3
"""Write docs/shared/search-index.js: which section of the course uses which word.

    python3 docs/_template/build-search-index.py           # write it
    python3 docs/_template/build-search-index.py --check   # fail if it is stale

Run it when a page's prose or headings change; CI runs --check.

WHY A GENERATED FILE, in a course whose pages have no build step. The pages still
have none: this file is data they load, like the lesson map in course.js, and a
page without it reads exactly as before — the search box says it has no index. It
is a `.js` file assigning one global, not `.json`, because the course is read by
double-clicking docs/index.html, and a browser will not `fetch` anything from a
file:// page. A <script> tag works everywhere.

WHAT IS INDEXED. The prose of every published page, split at its h2s and h3s, so
a result is a place rather than a 14,000-word lesson. Listings and diagrams are
left out: the same header is listed whole on a dozen pages, and a search for
`gpu_device` should find where it is explained. An identifier in the prose is
there, in <code>, and is indexed like any other word.

THE FORMAT is an inverted index, smallest thing that works:

    pages:    [["lessons/08-05-gjk.html", "8.5", "GJK: …"], …]
    sections: [[page, "4.2", "The sliver"], …]          "4.2" -> #sec-4.2
    common:   ["and", "engine", …]                    left out, and the reader is told
    terms:    "aabb 1f,3,2\\nabacus …"                  hex gaps between section ids

About 1 MB, 450 KB as GitHub Pages serves it, and course.js loads it only when a
reader opens the search box.
"""
import argparse
import html
import importlib.util
import json
import os
import re
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.dirname(HERE)
OUT = os.path.join(DOCS, "shared", "search-index.js")

# The heading-number rule has one home. A second copy here would send readers to
# the wrong section the day either changed.
_spec = importlib.util.spec_from_file_location(
    "check_curriculum", os.path.join(HERE, "check-curriculum.py"))
curriculum = importlib.util.module_from_spec(_spec)
sys.modules["check_curriculum"] = curriculum
_spec.loader.exec_module(curriculum)

LIVING_PAGES = [
    ("conventions.html", "", "Conventions"),
    ("math-toolbox.html", "", "Math Toolbox"),
    ("cpp-style.html", "", "C++ Style Guide"),
]

# Words in so many sections that they find nothing. A cut by frequency rather than
# a list of English: "every" and "exactly" are stop words in THIS course.
MAX_SHARE = 0.25

DROP = re.compile(r"<(script|style|svg|nav|head|pre)\b.*?</\1>", re.S)
HEADING = re.compile(r"(?=<h[23]\b)")
WORD = re.compile(r"[a-z_][a-z0-9_]{1,}")


def text_of(fragment: str) -> str:
    return " ".join(html.unescape(re.sub(r"<[^>]+>", " ", fragment)).split())


def words_of(fragment: str) -> set[str]:
    text = html.unescape(re.sub(r"<[^>]+>", " ", fragment)).lower().replace("’", "'")
    return set(WORD.findall(text))


def sections_of(page: str) -> list[tuple[str, str, str]]:
    """(number, title, html) for each h2/h3, in page order, numbered as course.js
    anchors them. Whatever precedes the first heading is the lesson's own entry."""
    body = DROP.sub(" ", page)
    parts = HEADING.split(body)
    result = [("", "", parts[0])]
    current, ordinal = None, 0
    for part in parts[1:]:
        tag = re.match(r"<h([23])\b[^>]*>(.*?)</h\1>", part, re.S)
        if not tag:
            continue
        number = curriculum.heading_number(tag.group(2))
        if tag.group(1) == "2":
            current, ordinal = number, 0
        else:
            ordinal += 1
            if number is None and current:
                number = f"{current}.{ordinal}"
        if number is None:
            # "By the end of this lesson you will be able to…" and its like: no number,
            # so no anchor to link to. Its words belong to the section it sits in.
            before = result[-1]
            result[-1] = (before[0], before[1], before[2] + part)
            continue
        # The Toolbox tags each heading with the lesson it came from; the result line
        # says where it is already.
        inner = re.sub(r'<span class="from">.*?</span>', "", tag.group(2))
        title = re.sub(r"^[\d.]+[a-z]?\.?\s*(?:[—–-]\s*)?", "", text_of(inner))
        result.append((number, title, part))
    return result


def build() -> str:
    with open(os.path.join(DOCS, "index.html"), encoding="utf-8") as fh:
        modules, _, _ = curriculum.parse_index(fh.read())
    pages = [(l.href, l.lesson_id, text_of(l.title))
             for m in modules for l in m.rows if l.published and l.href]
    pages += LIVING_PAGES

    sections: list[list] = []
    postings: dict[str, list[int]] = defaultdict(list)
    for p, (href, _, _) in enumerate(pages):
        with open(os.path.join(DOCS, href), encoding="utf-8") as fh:
            page = fh.read()
        for number, title, fragment in sections_of(page):
            sid = len(sections)
            sections.append([p, number, title])
            for word in words_of(fragment):
                postings[word].append(sid)

    limit = MAX_SHARE * len(sections)
    lines, common = [], []
    for word in sorted(postings):
        ids = postings[word]
        if len(ids) > limit:
            common.append(word)
            continue
        gaps, previous = [], -1
        for i in ids:
            gaps.append(format(i - previous, "x"))
            previous = i
        lines.append(word + " " + ",".join(gaps))

    dump = lambda value: json.dumps(value, ensure_ascii=False, separators=(",", ":"))
    return ("/* Generated by docs/_template/build-search-index.py. Do not edit. */\n"
            "window.COURSE_SEARCH = {\n"
            f'"pages": {dump([list(p) for p in pages])},\n'
            f'"sections": {dump(sections)},\n'
            f'"common": {dump(common)},\n'
            f'"terms": {dump(chr(10).join(lines))}\n'
            "};\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true",
                        help="compare with the committed file instead of writing it")
    args = parser.parse_args()

    text = build()
    current = None
    if os.path.exists(OUT):
        with open(OUT, encoding="utf-8") as fh:
            current = fh.read()
    if args.check:
        if current == text:
            print("search index is up to date")
            return 0
        print("search index is STALE: run python3 docs/_template/build-search-index.py")
        return 1
    if current != text:
        with open(OUT, "w", encoding="utf-8") as fh:
            fh.write(text)
    print(f"docs/shared/search-index.js: {len(text) / 1e6:.2f} MB"
          f"{'' if current != text else ', unchanged'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
