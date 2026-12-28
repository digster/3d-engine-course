// tests/build_rules/control.cpp — breaks no rule, and must compile. Lesson 9.1.
//
// If this fails, the four tests beside it are passing for the wrong reason.
#include <array>
#include <cstddef>

namespace
{

struct shape
{
    virtual ~shape() = default;
    [[nodiscard]] virtual float area() const = 0;
};

struct square final : shape
{
    [[nodiscard]] float area() const override { return 4.0f; }
};

} // namespace

float control(int n);
float control(int n)
{
    const std::array<float, 3> weight{1.0f, 2.0f, 3.0f};
    return square{}.area() * static_cast<float>(n) * weight[static_cast<std::size_t>(n % 3)];
}
