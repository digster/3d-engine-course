#!/usr/bin/env python3
"""tools/apidoc.py — write docs/api/ from the engine's public headers, and docs/guide.html. Lesson 9.13.

    python3 tools/apidoc.py            write it: one page for each header, and an index of every name
    python3 tools/apidoc.py --check    write nothing, and fail if
                                         - a page is not what the headers say today,
                                         - a type or a free function has no comment,
                                         - a comment names a member or a function that does not exist

The headers are the only source. Nobody edits a page in docs/api/, and nobody writes a list: what is declared under
engine/include/engine/ is public (Lesson 5.1), and what is public is here.

docs/guide.html is written by hand, in tools/guide.in.html, all but the code: @@CODE:Moving@@ is the part of
demos/first_game/main.cpp that begins with `// ---- Moving ----`. The build compiles it, so the guide cannot show anything
that does not compile.

Why not Doxygen? It is a good program, it understands all of C++, and with our comments it works: try it
(`INPUT = engine/include`). But it is a large tool to install for whoever wants to change a comment, its pages do not look
like the course's, and it does not know what "Lesson 8.14 §4" is. We read headers in one style, our own, and three hundred
lines are enough for that. scratch/verify_913.py asks Doxygen whether we have forgotten something.
"""
import argparse
import html
import importlib.util
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from cpp_reader import everything, read_header   # noqa: E402

HEADERS = ROOT / "engine/include/engine"
DOCS = ROOT / "docs"
OUT = DOCS / "api"

ROOMS = {
    "core": "Memory, time, input, threads, logs, files: what a program needs before it draws anything.",
    "math": "Vectors, matrices, rotations, boxes.",
    "platform": "How a program starts, and who calls whom.",
    "asset": "Files into things, each once, by name.",
    "ecs": "Entities, components, and who hangs on whom.",
    "scene": "Levels as text, and reading them again while the program runs.",
    "gfx": "Both renderers: the one on the CPU, and the one on the card.",
    "anim": "Skeletons, skins, clips.",
    "audio": "Sounds, and where they come from.",
    "phys": "Bodies, contacts, joints, and somebody who walks.",
    "ui": "Panels, the editor, and handles in the picture. For tools, and not for a game's own menus.",
}

# What needs no comment: arithmetic that means what it means in mathematics, `name_of(x)`, and what is forbidden.
SAYS_ENOUGH = re.compile(r"operator|name_of$")

# Not ours, or not code at all: mathematics, HLSL, the C library.
NOT_OURS = {"abort", "ddx", "ddy", "rand", "normalise", "conj", "ln", "exp", "log", "sec", "make_texture"}


def _load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


shared = _load("apply_shared", DOCS / "_template/apply-shared.py")


def page_of(header):
    """core/handle.hpp -> core-handle.html"""
    return header.relative_to(HEADERS).as_posix()[:-4].replace("/", "-") + ".html"    # `str` has \\ in it on Windows


def lessons():
    out = {}
    for p in sorted((DOCS / "lessons").glob("*.html")):
        m = re.match(r"(\d\d)-(\d\d)(b?)-", p.name)
        if m:
            out[f"{int(m.group(1))}.{int(m.group(2))}{m.group(3)}"] = f"../lessons/{p.name}"
    return out


class book:
    """All headers, and where each name is."""

    def __init__(self):
        self.headers = [(p, read_header(p)) for p in sorted(HEADERS.rglob("*.hpp"), key=pathlib.Path.as_posix)]
        self.lessons = lessons()
        self.at = {}          # "engine::aabb" -> "math-bounds.html#aabb"
        self.short = {}       # "aabb" -> the same, or None if two things are called that
        self.members = {}     # "aabb" -> {"min", "max", ...}
        self.names = set()
        for path, h in self.headers:
            taken = {}
            for i in h.items:
                if i.kind == "heading":
                    continue
                self.anchor(i, taken)
                full = (i.space + "::" if i.space else "") + i.name
                link = f"{page_of(path)}#{i.id}"
                self.at.setdefault(full, link)
                for one in i.name.split(", "):
                    had = self.short.get(one, link)
                    self.short[one] = had if had is not None and had.split("#")[0] == link.split("#")[0] else None
                for m in i.inside:
                    if m.kind != "heading":
                        self.anchor(m, taken, i.name + "-")
            for full, i in everything(h.items):
                parts = full.split("::")
                self.names.add(parts[-1])
                for a, b in zip(parts, parts[1:]):
                    self.members.setdefault(a, set()).add(b)

    @staticmethod
    def anchor(i, taken, before=""):
        name = before + re.sub(r"\W+", "-", i.name.split(", ")[0].replace("operator", "op-").replace("~", "not-")).strip("-")
        signs = {"+": "add", "-": "sub", "*": "mul", "/": "div", "=": "eq", "!": "not", "<": "lt", ">": "gt", "[": "at", "(": "call"}
        if "operator" in i.name:
            name = before + "op-" + "-".join(signs.get(c, c) for c in i.name.replace("operator", "").strip() if c in signs or c.isalnum())
        taken[name] = taken.get(name, 0) + 1
        i.id = name if taken[name] == 1 else f"{name}-{taken[name]}"

    # ---- Comments into HTML

    def words(self, text):
        """One line of prose: `code`, **bold**, *slanted*, links to lessons and to names of ours."""
        out = []
        for k, piece in enumerate(re.split(r"`([^`]+)`", text)):
            if k % 2:
                name = re.sub(r"^engine::|\(.*$", "", piece)
                to = self.at.get("engine::" + name) or self.short.get(name) or (self.short.get(name.split("::")[0]) if "::" in name else None)
                code = f"<code>{html.escape(piece)}</code>"
                out.append(f'<a href="{to}">{code}</a>' if to else code)
                continue
            piece = html.escape(piece, quote=False)
            piece = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", piece)
            piece = re.sub(r"(?<![\w*])\*(?!\s)([^*]+?)(?<!\s)\*(?![\w*])", r"<em>\1</em>", piece)

            def lesson(m):
                to = self.lessons.get(m.group(2))
                return m.group(1) + (f'<a href="{to}">{m.group(2)}</a>' if to else m.group(2)) + m.group(3)
            piece = re.sub(r"(\b[Ll]essons? |\bLESSON |\()(\d\.\d{1,2}b?)()\b", lesson, piece)
            piece = re.sub(r"(\b)(\d\.\d{1,2}b?)( §)", lesson, piece)
            piece = re.sub(r"(https?://[^\s<)]+[^\s<).,])", r'<a href="\1">\1</a>', piece)
            out.append(piece)
        return "".join(out)

    def prose(self, doc):
        """Paragraphs, lists, what is indented as it stands, and @param."""
        out, lines, k = [], doc.split("\n"), 0

        def paragraph(start):
            took = []
            k = start
            while k < len(lines) and lines[k].strip() and not re.match(r"\s*([-*]|\d+\.) |@", lines[k]) or k == start:
                took.append(lines[k].strip())
                k += 1
                if k < len(lines) and lines[k].startswith("    ") and not took[-1].endswith((",", "-", "—")) and lines[k - 1].strip() == "":
                    break
            return " ".join(took), k

        while k < len(lines):
            ln = lines[k]
            if not ln.strip():
                k += 1
            elif ln.startswith("    "):
                block = []
                while k < len(lines) and (lines[k].startswith("    ") or not lines[k].strip()):
                    block.append(lines[k][4:])
                    k += 1
                code = "\n".join(block).strip("\n")
                out.append(f'<pre class="api-as-is"><code>{html.escape(code)}</code></pre>')
            elif ln.startswith("@"):
                rows = []
                while k < len(lines) and lines[k].startswith("@"):
                    tag, _, rest = lines[k][1:].partition(" ")
                    k += 1
                    while k < len(lines) and lines[k].strip() and not lines[k].startswith("@"):
                        rest += " " + lines[k].strip()
                        k += 1
                    while k < len(lines) and not lines[k].strip() and k + 1 < len(lines) and lines[k + 1].startswith("@"):
                        k += 1
                    name, _, what = rest.strip().partition(" ") if tag == "param" else ("returns" if tag.startswith("return") else tag, "", rest)
                    rows.append(f"<dt><code>{html.escape(name)}</code></dt><dd>{self.words(what.strip())}</dd>" if tag == "param"
                                else f"<dt>{html.escape(name)}</dt><dd>{self.words(what.strip())}</dd>")
                out.append('<dl class="api-params">' + "".join(rows) + "</dl>")
            elif re.match(r"\s*([-*]|\d+\.) ", ln):
                mark = "ol" if re.match(r"\s*\d", ln) else "ul"
                entries = []
                while k < len(lines) and lines[k].strip():
                    m = re.match(r"\s*(?:[-*]|\d+\.) +(.*)", lines[k])
                    if m:
                        entries.append(m.group(1))
                    elif entries and lines[k].startswith(" "):
                        entries[-1] += " " + lines[k].strip()
                    else:
                        break
                    k += 1
                    if k + 1 < len(lines) and not lines[k].strip() and re.match(r"\s*([-*]|\d+\.) ", lines[k + 1]):
                        k += 1
                out.append(f"<{mark}>" + "".join(f"<li>{self.words(e)}</li>" for e in entries) + f"</{mark}>")
            elif re.fullmatch(r"[-=#]{6,}", ln):
                k += 1
            elif re.fullmatch(r"#(\s.*)?\s#", ln):               # a box drawn with # round something important
                said = ln.strip("# ").strip()
                if said:
                    out.append(f"<p><strong>{self.words(said)}</strong></p>")
                k += 1
            elif re.fullmatch(r"-{3,}\s+\S.*", ln):          # a title in the middle of a comment
                title = ln.strip("- ").strip()
                out.append(f'<p class="api-sub">{self.words(title.capitalize() if title.isupper() else title)}</p>')
                k += 1
            else:
                text, k = paragraph(k)
                out.append(f"<p>{self.words(text)}</p>")
        return "\n".join(out)

    def first_sentence(self, doc):
        text = re.split(r"\n\s*\n|\n    |\n@", doc.strip())[0].replace("\n", " ")
        m = re.match(r"(.+?[.:?!])(?=\s+[A-Z`*(]|$)", text)
        s = (m.group(1) if m else text).rstrip(":")
        return self.words(s if s.count("**") % 2 == 0 else s.replace("**", ""))

    # ---- Declarations into HTML

    def signature(self, code, own=""):
        """With links on our types, and one parameter on each line if it is long. `own` is the thing itself: no link."""
        code = re.sub(r"= \{.{160,}$", "= { ... }", code)
        if len(code) > 92 and "(" in code:
            depth, parts, cur = 0, [], ""
            i = code.index("(") + 1
            for c in code[i:]:
                depth += c in "([{<"
                if c in ")]}>":
                    depth -= 1
                    if depth < 0:
                        break
                if c == "," and depth == 0:
                    parts.append(cur + ",")
                    cur = ""
                else:
                    cur += c
            rest = code[i + sum(map(len, parts)) + len(cur):]
            if len(parts) > 0:
                code = code[:i] + "\n    " + "\n    ".join(p.strip() for p in (*parts, cur)) + rest
        out = []
        for word in re.split(r"([A-Za-z_][\w:]*)", code):
            to = self.short.get(re.sub(r"^(?:\w+::)+", "", word)) if re.fullmatch(r"[A-Za-z_][\w:]*", word) else None
            if to and word != own and not word.startswith(("std::", "SDL_")):
                out.append(f'<a href="{to}">{html.escape(word)}</a>')
            elif word in KEYWORDS:
                out.append(f'<span class="api-k">{word}</span>')
            else:
                out.append(html.escape(word))
        return "".join(out)

    def members_of(self, i):
        out = []
        for group in groups(i.inside):
            if group[0].kind == "heading":
                out.append(f'<h4>{html.escape(group[0].name)}</h4>' + self.prose(group[0].doc))
                continue
            codes = "\n".join(f'<span id="{m.id}">{self.signature(m.code, m.name)}</span>' for m in group)
            doc = "\n\n".join(m.doc for m in group if m.doc)
            out.append(f'<div class="api-m"><pre class="api-sig"><code>{codes}</code></pre>' + (f'<div class="api-doc">{self.prose(doc)}</div>' if doc else "") + "</div>")
        return "\n".join(out)

    def body(self, h):
        out, n = [], 0
        items = h.items
        if items and items[0].kind != "heading":
            out.append('<h2 id="contents">What is in it</h2>')
        for group in groups(items):
            first = group[0]
            if first.kind == "heading":
                n += 1
                out.append(f'<h2 id="part-{n}">{html.escape(first.name.strip().rstrip(".").capitalize() if first.name.isupper() else first.name.strip())}</h2>\n' + self.prose(first.doc))
                continue
            doc = "\n\n".join(m.doc for m in group if m.doc)
            names = ", ".join(dict.fromkeys(x for m in group for x in m.name.split(", ")))
            out.append(f'<section class="api-i"><h3 id="{first.id}">{html.escape(names)}</h3>')
            sigs = "\n".join(f'<span id="{m.id}">{self.signature(m.code, m.name)}</span>' if m is not first else self.signature(m.code, m.name) for m in group)
            space = first.space.removeprefix("engine").removeprefix("::")
            out.append(f'<pre class="api-sig"><code>{sigs}</code></pre>' + (f'<p class="api-space">in <code>{first.space}</code></p>' if space else ""))
            if not doc and first.name == "name_of":
                doc = "The name of a value, for logs."
            out.append(self.prose(doc))
            for m in group:
                if m.inside:
                    out.append(self.members_of(m))
            out.append("</section>")
        return "\n".join(out)

    # ---- Pages

    def guide(self):
        with open(ROOT / "demos/first_game/main.cpp", encoding="utf-8") as fh:
            parts = re.split(r"^ *// ---- (.+?) ----\n", fh.read(), flags=re.M)
        parts = dict(zip(parts[1::2], parts[2::2]))

        def code(m):
            lines = parts.pop(m.group(1)).split("\n\n} // namespace")[0].rstrip().split("\n")
            if lines[-1] == "};":                    # the class ends here, but not for the reader
                lines.pop()
            margin = min(len(ln) - len(ln.lstrip()) for ln in lines if ln.strip())
            text = html.escape("\n".join(ln[margin:] for ln in lines).strip("\n"))
            return ('<figure class="listing nofold"><figcaption><span class="path">demos/first_game/main.cpp</span><span class="lang" data-lang="cpp">C++</span></figcaption>'
                    f'<pre><code class="lang-cpp">{text}</code></pre></figure>')
        with open(ROOT / "tools/guide.in.html", encoding="utf-8") as fh:
            main = re.sub(r"@@CODE:(.+?)@@", code, fh.read())
        if parts:
            sys.exit(f"apidoc: tools/guide.in.html does not show {list(parts)}")
        page = self.page("A First Game", "From an empty file to a small game with this engine, in six steps, for somebody who has not read the course.", main, "Guide")
        return page.replace('"../', '"').replace('href="index.html">API', 'href="api/index.html">API').replace('class="idx-l" href="index.html"', 'class="idx-l" href="api/index.html"')

    def page(self, title, description, main, eyebrow, before="", after="", extra=""):
        css = shared.REGIONS[0]
        script = shared.REGIONS[1]
        return f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title)} · Engine API</title>
<meta name="description" content="{html.escape(description)}">
{css.begin}{css.render("../", "")}{css.end}
<link rel="stylesheet" href="../shared/api.css">
</head>
<body>
<!-- Written by tools/apidoc.py from the headers. Do not edit: change the comment in the header. -->

<header class="masthead">
  <div class="masthead-inner">
    <a class="course" href="../index.html">Build a Professional 3D Game Engine</a>
    <span class="spacer"></span>
    <a href="../index.html">Contents</a>
    <a href="index.html">API</a>
    <button class="theme-toggle" id="theme-toggle" type="button" aria-label="Toggle colour theme">Theme</button>
  </div>
</header>

<div class="wrap">
  <nav class="lesson-nav" aria-label="Page navigation">{before}
    <a class="idx-l" href="index.html"><span class="dir">Index</span><span class="ttl">Every name</span></a>{after}
  </nav>
  <div class="lesson-head">
    <div class="eyebrow">{eyebrow}</div>
    <h1>{html.escape(title).replace("/", "/<wbr>").replace("_", "_<wbr>")}</h1>
  </div>
{main}
</div>
{extra}{script.begin}{script.render("../", "")}
{script.end}
</body>
</html>
'''

    def header_page(self, k):
        path, h = self.headers[k]
        name = path.relative_to(HEADERS).as_posix()
        title, _, purpose = h.about.split("\n")[0].partition(" — ")
        about = "\n".join(h.about.split("\n")[1:]).strip("\n")
        contents = []
        for group in groups(h.items):
            if group[0].kind == "heading":
                continue
            doc = next((m.doc for m in group if m.doc), "")
            names = ", ".join(dict.fromkeys(m.name for m in group))
            contents.append(f'<li><a href="#{group[0].id}"><code>{html.escape(names)}</code></a> {self.first_sentence(doc) if doc else ""}</li>')

        def side(j, cls, word):
            if not 0 <= j < len(self.headers):
                return ""
            p = self.headers[j][0]
            return f'\n    <a class="{cls}" href="{page_of(p)}"><span class="dir">{word}</span><span class="ttl">{p.relative_to(HEADERS).as_posix()}</span></a>'
        main = (f'<p class="deck">{self.words(purpose.strip())}</p>\n<pre class="api-sig"><code>#include &lt;engine/{name}&gt;</code></pre>\n'
                + (f'<details class="toc" open><summary>On this page</summary><ul class="api-toc">{"".join(contents)}</ul></details>\n' if contents else "")
                + (f'<div class="api-about">{self.prose(about)}</div>\n' if about else "") + self.body(h))
        return self.page(name, re.sub(r"[`*]", "", purpose.strip()) or name, main, f"API · {name.split('/')[0]}", side(k - 1, "prev-l", "← Previous"), side(k + 1, "next-l", "Next →"))

    def index_page(self):
        rooms = []
        for room, what in ROOMS.items():
            rows = []
            for path, h in self.headers:
                if path.parent.name != room:
                    continue
                purpose = h.about.split("\n")[0].partition(" — ")[2]
                rows.append(f'<tr><td><a href="{page_of(path)}"><code>{path.name}</code></a></td><td>{self.words(purpose)}</td></tr>')
            rooms.append(f'<h2 id="{room}">{room}</h2>\n<p>{what}</p>\n<div class="tbl-scroll"><table><tbody>{"".join(rows)}</tbody></table></div>')
        names = []
        for path, h in self.headers:
            for i in h.items:
                if i.kind != "heading" and i.name and not i.name.startswith("operator"):
                    names.append((i.name.lower(), i.name, page_of(path) + "#" + i.id, i.kind))
                    names += [(m.name.lower(), f"{i.name}::{m.name}", page_of(path) + "#" + m.id, m.kind) for m in i.inside
                              if m.kind in ("function", "struct", "enum", "class") and m.name != i.name and not m.name.startswith(("operator", "~"))]
        seen, entries = set(), []
        for _, name, to, _kind in sorted(names):
            if name not in seen:
                seen.add(name)
                entries.append(f'<li><a href="{to}">{html.escape(name)}</a></li>')
        total = sum(1 for _, h in self.headers for _ in everything(h.items))
        main = f'''  <p class="deck">Everything that a program may use, from the comments in the headers: {len(self.headers)} headers, and {total} names in them. The first page to read is
    <a href="../guide.html">A First Game</a>.</p>
  <label class="api-find">Find a name <input id="api-find" type="search" autocomplete="off" spellcheck="false" placeholder="raycast"></label>
  <ul class="api-names" id="api-names" hidden>{"".join(entries)}</ul>
  <p class="api-none" id="api-none" hidden>Nothing here is called that. The search at the top of the course's pages looks through the lessons.</p>
{chr(10).join(rooms)}'''
        script = '''<script>
/* The list is in the page, so this works from a file and offline. Without scripts there are still the tables. */
(function () {
  var box = document.getElementById("api-find"), list = document.getElementById("api-names"), none = document.getElementById("api-none");
  var items = Array.prototype.map.call(list.children, function (li) { return [li.textContent.toLowerCase(), li]; });
  box.addEventListener("input", function () {
    var want = box.value.trim().toLowerCase(), shown = 0;
    items.forEach(function (i) {
      var last = i[0].slice(i[0].lastIndexOf("::") + 2);
      var ok = want !== "" && shown < 60 && (want.length < 3 ? last.indexOf(want) === 0 : i[0].indexOf(want) !== -1);
      i[1].hidden = !ok;
      if (ok) { shown += 1; }
    });
    list.hidden = shown === 0;
    none.hidden = want === "" || shown !== 0;
  });
})();
</script>
'''
        return self.page("Engine API", "Every public name of the engine: a page for each header, written from its comments.", main, "Reference", extra=script)

    def write(self):
        pages = {page_of(p): self.header_page(k) for k, (p, _) in enumerate(self.headers)}
        pages["index.html"] = self.index_page()
        pages["../guide.html"] = self.guide()
        return pages

    # ---- What is wrong with the headers

    def complaints(self):
        code = set()
        for p in sorted([*(ROOT / "engine").rglob("*.[hc]pp"), *(ROOT / "demos").rglob("*.[hc]pp")]):
            code |= set(re.findall(r"[A-Za-z_]\w*", re.sub(r"//[^\n]*", "", p.read_text(encoding="utf-8"))))

        def walk(items, owner):
            for i in items:
                yield i.name or owner, i.doc, i.line
                yield from walk(i.inside, i.name)
        for path, h in self.headers:
            where = path.relative_to(ROOT).as_posix()
            if " — " not in h.about.split("\n")[0]:
                yield f"{where}:1: the first line does not say what the header is for"
            for i in h.items:
                if i.kind != "heading" and not i.doc and not i.shares and not SAYS_ENOUGH.search(i.name) and "= delete" not in i.code:
                    yield f"{where}:{i.line}: {i.kind} {i.name} has no comment"
            for name, doc, line in [("the top of the file", h.about, 1), *walk(h.items, "")]:
                for piece in re.findall(r"(?<!`)`([^`\n]+)`", doc):
                    for owner, member in re.findall(r"\b([a-z_]\w*)::([A-Za-z_]\w*)(?!\*)", piece):
                        if owner in self.members and member not in self.members[owner] and member not in code and not member.endswith("_"):
                            yield f"{where}:{line}: {name} speaks of `{piece}`, and {owner} has no {member}"
                    called = re.fullmatch(r"(?:[\w.:>-]*?[.:>])?([a-z_]\w*)\([^)]*\)", piece)
                    if called and called.group(1) not in self.names | code | NOT_OURS and not re.search(r"[^\x00-\x7f]", piece):
                        yield f"{where}:{line}: {name} speaks of `{piece}`, and there is no {called.group(1)}"


KEYWORDS = set("""alignas auto bool char class concept const constexpr default delete double enum explicit false final float friend inline int long mutable
namespace noexcept nullptr operator override private protected public requires return short signed sizeof static struct template this true typename union
unsigned using virtual void volatile""".split())


def groups(items):
    """Things that share one comment stand together."""
    out = []
    for i in items:
        if i.kind != "heading" and i.shares and out and out[-1][0].kind != "heading" and not i.inside and not out[-1][-1].inside:
            out[-1].append(i)
        else:
            out.append([i])
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    b = book()
    wrong = list(b.complaints())
    pages = b.write()
    there = {p.name: p.read_text(encoding="utf-8") for p in OUT.glob("*.html")} if OUT.is_dir() else {}
    if (DOCS / "guide.html").is_file():
        there["../guide.html"] = (DOCS / "guide.html").read_text(encoding="utf-8")
    if args.check:
        wrong += [f"docs/api/{n}: {'is not there' if n not in there else 'is old'}. Run tools/apidoc.py" for n in pages if there.get(n) != pages[n]]
        wrong += [f"docs/api/{n}: its header is gone. Run tools/apidoc.py" for n in there if n not in pages]
    else:
        OUT.mkdir(exist_ok=True)
        for n in there:
            if n not in pages:
                (OUT / n).unlink()
        for n, text in pages.items():
            if there.get(n) != text:
                (OUT / n).write_text(text, encoding="utf-8", newline="\n")
    for w in wrong:
        print(w)
    print(f"apidoc: {len(b.headers)} headers, {sum(1 for _, h in b.headers for _ in everything(h.items))} names, "
          + (f"{len(wrong)} complaint(s)" if wrong else "no complaints"))
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main())
