// tests/build_rules/loses_digits.cpp — must NOT compile with warnings as errors. Lesson 9.1.
//
// A frame counter in a float stops counting at 16,777,216: Lesson 1.3's clock, after
// three days and five hours at sixty frames a second.
float loses_digits(int frame);
float loses_digits(int frame)
{
    float counter = frame;
    return counter;
}
