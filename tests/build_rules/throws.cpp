// tests/build_rules/throws.cpp — must NOT compile: exceptions are off. Lesson 9.1.
int throws(int x);
int throws(int x)
{
    try
    {
        if (x > 0) { throw x; }
    }
    catch (int e) { return e; }
    return 0;
}
