"""tools/cpp_reader.py — what a header of ours offers, and what its comments say about it. Lesson 9.13.

    headers = read_header("engine/include/engine/core/handle.hpp")

This is not a C++ parser. It is a reader for headers that are written in OUR style (docs/cpp-style.html), and that is a
much smaller thing: it finds where a declaration ends, which comment stands above it, and which names are public. It does
not know what a type is. scratch/verify_913.py compares what it finds with what Doxygen finds.

How it works. A declaration ends at a `;`, or with a `{...}` that is a body. So walk through the text, count brackets, and
at each end look at what came before:

    namespace x {            go in
    struct x : y {           go in, and remember what is public
    enum class x {           read the names
    f(...) {                 a function; its body is not ours, skip it
    x{...};                  a value; the braces belong to it

Four kinds of comments mean something:

    //  at the top of the file       what the header is for
    /// before a declaration         what it is
    ///< behind one                  the same, on the same line
    // ---- A title ----            a heading, with whatever stands under it
"""
from dataclasses import dataclass, field
import re


@dataclass
class item:
    kind: str                    # namespace, class, struct, enum, function, variable, type, concept, macro, value, heading
    name: str = ""
    code: str = ""               # the declaration without its body
    doc: str = ""
    line: int = 0
    space: str = ""              # the namespace, for what stands directly in one: "engine::phys"
    shares: bool = False         # it stands directly under another one and has no comment: that one's is for both
    inside: list = field(default_factory=list)


@dataclass
class header:
    path: str
    about: str = ""
    items: list = field(default_factory=list)


TOKEN = re.compile(r'''
      (?P<doc_after>///<[^\n]*)
    | (?P<doc>///(?!/)[^\n]*)
    | (?P<plain>//[^\n]*)
    | (?P<block>/\*.*?\*/)
    | (?P<raw>R"\((?s:.*?)\)")
    | (?P<string>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])+')
    | (?P<directive>^[ \t]*\#(?:\\\n|[^\n])*)
    | (?P<open>[({\[])
    | (?P<close>[)}\]])
    | (?P<end>;)
    | (?P<newline>\n)
    | (?P<word>[A-Za-z_]\w*)
    | (?P<other>.)
''', re.X | re.S | re.M)

NOT_NAMES = {"const", "noexcept", "override", "final", "requires", "default", "delete", "if", "sizeof", "alignas", "decltype", "explicit", "operator"}


def squeeze(code):
    """One declaration on one line, without what does not matter to somebody who calls it."""
    code = re.sub(r"\[\[[^\]]*\]\]", " ", code)
    code = re.sub(r"\b(ENGINE_\w*API|SDLCALL)\b", " ", code)
    code = re.sub(r"\s+", " ", code).strip()
    code = re.sub(r"^((?:template ?<.*?> )?)(?:(?:inline|extern) )+", r"\1", code)
    code = re.sub(r"\s*([(),])\s*", r"\1", code).replace(",", ", ")
    return re.sub(r"\)(?=[A-Za-z:])", ") ", code).strip()


def without_template(code):
    """`template <...>` and `requires (...)` taken off the front."""
    while re.match(r"\s*template\b", code):
        i = code.index("<")
        depth = inside = 0
        while i < len(code):
            inside += {"(": 1, ")": -1}.get(code[i], 0)       # `(1 < 2)` is no bracket of a template's
            depth += {"<": 1, ">": -1}.get(code[i], 0) if inside == 0 else 0
            i += 1
            if depth == 0:
                break
        code = code[i:]
        m = re.match(r"\s*requires\s*\(", code)
        if m:
            i, depth = m.end(), 1
            while depth:
                depth += {"(": 1, ")": -1}.get(code[i], 0)
                i += 1
            code = code[i:]
    return code.strip()


def outside_brackets(code):
    """The text with everything in brackets blanked out, so that one may look for `(`, `=` and `:` in what is left."""
    out, depth = [], 0
    for c in code:
        if c in ")]}":
            depth -= 1
        out.append(c if depth == 0 else " ")
        if c in "([{":
            depth += 1
    return "".join(out)


class reader:
    def __init__(self, text):
        self.tokens = [(m.lastgroup, m.group(), m.start()) for m in TOKEN.finditer(text)]
        self.text = text
        self.at = 0

    def line(self, offset):
        return self.text.count("\n", 0, offset) + 1

    def skip_brackets(self):
        """From an opening bracket to behind the one that closes it."""
        depth = 0
        while self.at < len(self.tokens):
            kind = self.tokens[self.at][0]
            self.at += 1
            depth += {"open": 1, "close": -1}.get(kind, 0)
            if depth == 0:
                return

    def read(self, items, owner="", public=True, in_enum=False):
        """Everything up to the bracket that closes the place where we are."""
        doc, plain, code, start = [], [], "", None
        blank = True          # was there an empty line before this?
        newlines = 0
        last = None           # the item that a `///<` belongs to
        while self.at < len(self.tokens):
            kind, text, offset = self.tokens[self.at]
            self.at += 1

            if kind == "newline":
                newlines += 1
                if newlines >= 2:
                    blank = True
                    if not code.strip():
                        self.heading(items, plain, public)
                        plain, doc = [], []
                if code:
                    code += " "
                continue
            if kind == "other" and text.isspace():
                if code:
                    code += " "
                continue
            newlines = 0

            if kind == "doc_after":
                target = last
                if code.strip() and not in_enum:
                    doc.append(text[4:])          # in the middle of a declaration that goes on
                elif target is not None:
                    if target.doc and getattr(target, "open_doc", False):
                        target.doc += "\n" + text[4:]
                    else:
                        target.doc = (target.doc + "\n\n" if target.doc else "") + text[4:]
                    target.open_doc = True
                    target.shares = False
                elif in_enum:
                    self.pending_after = text[4:]
                continue
            if kind == "doc":
                if last is not None and getattr(last, "open_doc", False) and not doc and not blank and not code.strip():
                    last.doc += "\n" + text[3:]    # a `///<` that goes on on the next line
                    continue
                if not code.strip():
                    doc.append(text[3:])
                continue
            if kind == "plain":
                if not code.strip() and not doc:
                    plain.append(text[2:])
                continue
            if kind == "block":
                continue
            if kind == "directive":
                m = re.match(r"\s*#\s*define\s+(\w+)(\([^)]*\))?", text)
                if m and doc:
                    last = item("macro", m.group(1), f"#define {m.group(1)}{m.group(2) or ''}", "\n".join(doc), self.line(offset))
                    items.append(last)
                doc, plain, blank = [], [], False
                continue

            if in_enum:
                if kind == "close":
                    if code.strip():
                        last = self.value(items, code, doc, offset)
                    return
                if text == ",":
                    last = self.value(items, code, doc, offset)
                    code, doc = "", []
                    continue
                if kind == "open":
                    here = offset
                    self.at -= 1
                    self.skip_brackets()
                    code += self.text[here:self.tokens[self.at - 1][2] + 1]
                    continue
                code += text
                continue

            if kind == "close":
                return
            if not code.strip():
                start = offset
            if text == ":" and code.strip() in ("public", "protected", "private"):
                public = code.strip() == "public"
                code, doc, plain, last = "", [], [], None
                continue
            if kind == "end":
                last = self.declaration(items, code, doc, start, public, owner, blank, last)
                code, doc, plain, blank = "", [], [], False
                continue
            if kind == "open" and text == "{":
                bare = without_template(re.sub(r"\[\[[^\]]*\]\]", " ", code))
                flat = outside_brackets(bare)
                space = re.match(r"(?:inline )?namespace\s*([\w:]*)", bare)
                if space or re.match(r'extern\s*"C"', bare):
                    inner = item("namespace", space.group(1) if space else "", line=self.line(offset))
                    self.read(inner.inside, "", True)
                    if inner.name and not inner.name.endswith("detail"):   # what has no name is nobody's business
                        for i in inner.inside:
                            i.space = inner.name + ("::" + i.space if i.space else "")
                        items.extend(inner.inside)
                    code, doc, plain, blank, last = "", [], [], False, None
                    continue
                thing = re.match(r"(?:typedef )?(class|struct|union|enum(?: class| struct)?)\b\s*(?:alignas\([^)]*\)\s*)?([\w:]*)", bare)
                if thing and "(" not in re.sub(r"alignas\([^)]*\)", "", bare):
                    kind_of = thing.group(1).split()[0]
                    new = item("enum" if kind_of == "enum" else kind_of, thing.group(2), squeeze(code), "\n".join(doc), self.line(start))
                    new.shares = not new.doc and not blank and last is not None
                    if kind_of == "enum":
                        self.read(new.inside, thing.group(2), True, True)
                    else:
                        self.read(new.inside, thing.group(2), kind_of != "class")
                    if public:
                        items.append(new)
                        last = new
                    code, doc, plain, blank = "", [], [], False
                    self.rest_of_line_after_type(items, new)
                    continue
                self.at -= 1
                here = offset
                started = re.search(r"\)[^()]*:(?!:)", flat) if "(" in flat else None
                gives = re.search(r"\w\s*$", bare)
                before = re.sub(r"\boperator\s*[^\s\w(]+", "", flat.split("(")[0])
                if "(" in flat and "=" not in before and not (started and gives and not re.search(r"\)\s*$", bare)):
                    self.skip_brackets()               # a function, and this is its body
                    last = self.declaration(items, code, doc, start, public, owner, blank, last)
                    code, doc, plain, blank = "", [], [], False
                    continue
                if re.search(r"\brequires\s*(\([^)]*\)\s*)?$", bare) or re.match(r"concept\b", bare):
                    self.skip_brackets()
                    code += "{ ... }"
                    continue
                self.skip_brackets()
                code += self.comments_out(here, self.tokens[self.at - 1][2] + 1)
                continue
            if kind == "open":
                here = offset
                self.at -= 1
                self.skip_brackets()
                code += self.comments_out(here, self.tokens[self.at - 1][2] + 1)
                continue
            code += text

    def comments_out(self, a, b):
        return re.sub(r"//[^\n]*", "", self.text[a:b])

    def rest_of_line_after_type(self, items, new):
        """Behind `struct x {...}` comes `;`, or a name for the one value of it: `} thing;`."""
        while self.at < len(self.tokens) and self.tokens[self.at][0] != "end":
            self.at += 1
        self.at += 1

    def heading(self, items, plain, public):
        """`// ---- A title ----` and what stands under it."""
        if not plain or not public:
            return
        lines = [ln.rstrip() for ln in plain]
        if re.fullmatch(r"\s*[-=]{8,}", lines[0]) and len(lines) > 2 and re.fullmatch(r"\s*[-=]{8,}", lines[2]):
            title, rest = lines[1].strip(), lines[3:]
        else:
            m = re.match(r"\s*-{4}-*\s+(\S.*?)\s*-*$", lines[0])
            if not m:
                return
            title, rest = m.group(1), lines[1:]
        items.append(item("heading", title, doc="\n".join(rest).strip("\n")))

    def value(self, items, code, doc, offset):
        code = squeeze(code)
        new = item("value", re.match(r"\w*", code).group(), code, "\n".join(doc), self.line(offset))
        new.shares = not doc and bool(items) and not behind(items[-1])
        if new.name:
            items.append(new)
        return new

    def declaration(self, items, code, doc, start, public, owner, blank, last):
        bare = without_template(re.sub(r"\[\[[^\]]*\]\]", " ", code)).strip()
        if not bare or not public or re.match(r"static_assert|friend\s+(class|struct)|using namespace|template", bare) or (bare.startswith("friend") and "operator" not in bare):
            return last
        clean = squeeze(code)
        if "(" in outside_brackets(clean):         # a constructor's `: a(b), c{d}` is about how, and not about what
            clean = re.sub(r"(\)(?: noexcept)?) ?:(?!:).*$", r"\1", clean)
        flat = outside_brackets(without_template(clean))
        m = re.match(r"(?:using|typedef)\s+(\w+)", bare)
        forward = re.fullmatch(r"(?:class|struct|enum(?: class)?)\s+[\w:]+(?:\s*:\s*[\w:]+)?", bare)
        if forward:
            return last
        if m:
            new = item("type", m.group(1), clean)
        elif bare.startswith("concept"):
            new = item("concept", bare.split()[1], clean)
        else:
            # A `std::function<void()>` and a `bool (*accept)(int)` have brackets, too, and are values.
            pointer = re.match(r"[\w:<>&* ]+\(\s*\*\s*(\w+)\s*\)\s*\(", without_template(clean))
            flat = re.sub(r"<[^<>]*>", "", re.sub(r"<[^<>]*>", "", flat))
            f = re.search(r"(operator\s*(?:\(\)|\[\]|[^\s\w(]+|\w[\w: ]*[*&]?)|~?[A-Za-z_]\w*)\s*\(", flat)
            before = re.sub(r"\boperator\s*[^\s\w(]+", "", flat.split("(")[0])
            if pointer:
                new = item("variable", pointer.group(1), clean)
            elif f and "=" not in before and flat[:f.start()].endswith("::"):
                return last                        # the body of something that was declared elsewhere
            elif f and not re.search(r"=", before) and f.group(1) not in NOT_NAMES:
                new = item("function", re.sub(r"^operator\s+(?=\W)", "operator", f.group(1)).strip(), clean)
            else:
                names = re.sub(r"[()\[\]{}<>]", " ", outside_brackets(re.sub(r"<[^<>]*>", "", re.sub(r"<[^<>]*>", "", without_template(clean)))))
                names = re.sub(r"=[^,]*", "", names)
                found = re.findall(r"([A-Za-z_]\w*)\s*(?::\s*\d+\s*)?(?=,|$)", names)
                if not found:
                    return last
                new = item("variable", ", ".join(found), clean)
        new.doc = "\n".join(doc)
        new.line = self.line(start)
        new.shares = not doc and not blank and last is not None and not behind(last)
        items.append(new)
        return new


def behind(i):
    """A `///<` is for what stands before it, and not for the next line."""
    return getattr(i, "open_doc", False)


def tidy(comment):
    """Take off the space behind `//` that all lines have."""
    lines = comment.split("\n")
    margin = min((len(ln) - len(ln.lstrip()) for ln in lines if ln.strip()), default=0)
    return "\n".join(ln[margin:].rstrip() for ln in lines).strip("\n")


def read_header(path, text=None):
    if text is None:
        with open(path, encoding="utf-8") as fh:
            text = fh.read()
    first = re.match(r"(?://[^\n]*\n)+", text)
    about = "\n".join(ln[2:] for ln in first.group().split("\n")) if first else ""
    r = reader(text[first.end():] if first else text)
    skipped = text[:first.end()].count("\n") if first else 0
    out = header(path, tidy(about))
    r.read(out.items)

    def finish(items):
        for i in items:
            i.doc = tidy(i.doc)
            i.line += skipped
            finish(i.inside)
    finish(out.items)
    return out


def everything(items, prefix=""):
    """Each item with its full name, from outside to inside."""
    for i in items:
        if i.kind == "heading":
            continue
        full = prefix or (i.space + "::" if i.space else "")
        for name in i.name.split(", "):
            yield full + name, i
        yield from everything(i.inside, full + i.name + "::")
