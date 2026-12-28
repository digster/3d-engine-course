// tests/build_rules/shadows.cpp — must NOT compile with warnings as errors. Lesson 9.1.
//
// The inner `nearest` is a new variable. The outer one, the answer, is never updated.
float shadows(const float* distance, int n);
float shadows(const float* distance, int n)
{
    float nearest = 1.0e30f;
    for (int i = 0; i < n; ++i)
    {
        const float nearest = distance[i];
        if (nearest < 0.0f) { return 0.0f; }
    }
    return nearest;
}
