// tests/build_rules/casts_down.cpp — must NOT compile: RTTI is off. Lesson 9.1.
struct base { virtual ~base() = default; };
struct derived final : base {};
bool casts_down(base& b);
bool casts_down(base& b) { return dynamic_cast<derived*>(&b) != nullptr; }
