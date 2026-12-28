"""python3 -m unittest discover tools — the places where our reader of headers has stumbled. Lesson 9.13."""
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from cpp_reader import everything, read_header   # noqa: E402


def read(text):
    return read_header("x.hpp", "// x.hpp — a test.\n#pragma once\n\nnamespace engine {\n\n" + text + "\n\n} // namespace engine\n").items


def names(text):
    return [n.removeprefix("engine::") for n, _ in everything(read(text))]


class Reader(unittest.TestCase):
    def test_a_body_is_skipped_and_what_follows_is_not(self):
        self.assertEqual(names("inline int a(int x) { if (x) { return 1; } return 2; }\nint b();"), ["a", "b"])

    def test_an_operator_with_an_equals_sign_is_a_function(self):   # it swallowed the rest of vec3.hpp
        self.assertEqual(names("constexpr v& operator+=(v& a, v b) { return a; }\nfloat dot(v a, v b);"), ["operator+=", "dot"])

    def test_braces_belong_to_a_value_or_to_a_constructor(self):
        self.assertEqual(names("struct s {\n  int a{3};\n  v b = {1, {2}};\n  s() : a{1}, b(c{2}) {}\n  int d;\n};"), ["s", "s::a", "s::b", "s::s", "s::d"])

    def test_a_value_may_have_brackets(self):
        self.assertEqual([(i.kind, i.name) for i in read("struct s {\n  std::function<void(int)> f;\n  bool (*g)(void*);\n  m h = m::one();\n};")[0].inside],
                         [("variable", "f"), ("variable", "g"), ("variable", "h")])

    def test_only_what_is_public(self):
        self.assertEqual(names("class c {\n  int hidden;\npublic:\n  int seen();\nprivate:\n  int a_;\n  struct deep { int x; };\n};\nint after();"), ["c", "c::seen", "after"])

    def test_two_names_in_one_line(self):
        self.assertEqual(names("struct s { float a = 0.0f, b = 1.0f; };"), ["s", "s::a", "s::b"])

    def test_a_comment_is_for_all_that_stand_under_it_without_a_gap(self):
        a, b, c = read("/// The two ends.\nint begin();\nint end();\n\nint alone();")
        self.assertEqual((a.doc, a.shares, b.doc, b.shares, c.doc, c.shares), ("The two ends.", False, "", True, "", False))

    def test_a_comment_behind_a_member_goes_on_on_the_next_line(self):
        s = read("struct s {\n  int a = 0;   ///< one\n               ///< two\n  int b = 0;   ///< three\n};")[0]
        self.assertEqual([m.doc for m in s.inside], ["one\ntwo", "three"])

    def test_a_comment_behind_something_is_not_for_the_next(self):
        s = read("struct s {\n  float t = 1;   ///< along the ray\n  bool hit() const;\n};")[0]
        self.assertEqual([(m.doc, m.shares) for m in s.inside], [("along the ray", False), ("", False)])

    def test_a_comment_above_a_forward_declaration_belongs_to_nobody(self):   # as it was in texture.hpp
        t, = read("/// About b.\nclass later;\n\nstruct b { int x; };")
        self.assertEqual((t.name, t.doc, t.shares), ("b", "", False))

    def test_a_body_that_stands_elsewhere_is_not_a_second_function(self):
        self.assertEqual(names("struct s { void f(); };\ninline void s::f() {}"), ["s", "s::f"])

    def test_templates_and_concepts(self):
        self.assertEqual(names("template <class T>\nconcept c = requires(const T& t) { t.x(); };\ntemplate <c T, int N = (1 < 2)>\nvoid f(T t);"), ["c", "f"])


if __name__ == "__main__":
    unittest.main()
