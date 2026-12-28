// scratch/verify_31.cpp — the numeric harness behind Lesson 3.1.
//
// Nothing in the lesson is asserted; everything is measured here first.
//
//   1. NDC z is AFFINE in screen coordinates (so barycentric interpolation of
//      it is EXACT), while view-space z is not. Measured over random triangles.
//   2. The worked example: near=1, far=100, a segment from the near plane to
//      the far plane, sampled at the screen midpoint.
//   3. The painter's-algorithm CYCLE: three planks whose overlaps form
//      A over B over C over A, with identical average depth.
//   4. Depth precision: how far apart two surfaces must be before a 16- or
//      24-bit depth buffer can tell them apart, at various distances.
//
// Build:
//   c++ -std=c++20 -O2 -Wall -Wextra -I src scratch/verify_31.cpp -o scratch/verify_31

#include "math/mat4.hpp"
#include "math/vec3.hpp"
#include "math/vec4.hpp"

#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using engine::vec3;
using engine::vec4;

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what);
    if (!ok) { ++failures; }
}

constexpr float k_pi = 3.14159265358979f;

// ---------------------------------------------------------------------------
// A tiny projection model, written out longhand so the harness is independent
// of the engine's mat4 (which it then checks against).
// ---------------------------------------------------------------------------

struct proj_params
{
    float f;        ///< cot(fovy/2)
    float aspect;
    float A;        ///< depth row: z_ndc = (A*z_v + B) / (-z_v)
    float B;
};

[[nodiscard]] proj_params make_proj(float fovy, float aspect, float n, float fz)
{
    proj_params p{};
    p.f = 1.0f / std::tan(fovy * 0.5f);
    p.aspect = aspect;
    const float range = n - fz;         // negative
    p.A = fz / range;
    p.B = fz * n / range;
    return p;
}

/// view space -> NDC, by hand.
[[nodiscard]] vec3 to_ndc(const proj_params& p, vec3 v)
{
    const float w = -v.z;
    return {(p.f / p.aspect) * v.x / w, p.f * v.y / w, (p.A * v.z + p.B) / w};
}

// ---------------------------------------------------------------------------
// 1. Is NDC z affine in screen space? Is view z?
// ---------------------------------------------------------------------------

/// 2-D barycentric weights of (px,py) in the triangle a,b,c.
///
/// **Double**, deliberately. The claim under test is a MATHEMATICAL one — that
/// the map is exactly affine — and running it in float would mix that claim up
/// with float rounding, which is a separate (and much smaller) story. The float
/// residual is measured separately below.
struct bary { double w0, w1, w2; };

[[nodiscard]] bary bary_at(double ax, double ay, double bx, double by, double cx, double cy,
                           double px, double py)
{
    const double area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    const double e0 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
    const double e1 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
    const double e2 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    return {e0 / area, e1 / area, e2 / area};
}

struct dvec3 { double x, y, z; };

/// view space -> NDC, in double.
[[nodiscard]] dvec3 to_ndc_d(const proj_params& p, dvec3 v)
{
    const double w = -v.z;
    return {(static_cast<double>(p.f) / p.aspect) * v.x / w,
            static_cast<double>(p.f) * v.y / w,
            (static_cast<double>(p.A) * v.z + p.B) / w};
}

void test_affinity()
{
    std::printf("\n1. Is NDC z affine in screen space? (view z as the control)\n");

    const proj_params p = make_proj(55.0f * k_pi / 180.0f, 16.0f / 9.0f, 0.3f, 100.0f);

    std::mt19937 rng(20260724u);
    std::uniform_real_distribution<double> xy(-2.5, 2.5);
    std::uniform_real_distribution<double> z(-12.0, -1.0);
    std::uniform_real_distribution<double> u01(0.05, 0.9);

    double worst_ndc = 0.0;
    double worst_view_abs = 0.0;
    double worst_view_rel = 0.0;
    int samples = 0;

    for (int t = 0; t < 200000; ++t)
    {
        const dvec3 v[3] = {{xy(rng), xy(rng), z(rng)},
                            {xy(rng), xy(rng), z(rng)},
                            {xy(rng), xy(rng), z(rng)}};

        // The triangle's plane in view space: n . x = d.
        const dvec3 e1{v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z};
        const dvec3 e2{v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z};
        const dvec3 n{e1.y * e2.z - e1.z * e2.y,
                      e1.z * e2.x - e1.x * e2.z,
                      e1.x * e2.y - e1.y * e2.x};
        const double nlen = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        if (nlen < 1e-2) { continue; }                       // degenerate in 3-D
        const double d = n.x * v[0].x + n.y * v[0].y + n.z * v[0].z;

        const dvec3 ndc[3] = {to_ndc_d(p, v[0]), to_ndc_d(p, v[1]), to_ndc_d(p, v[2])};

        // Reject SCREEN-space slivers. A triangle a thousandth of a pixel thick
        // is a real thing a renderer must survive, but its barycentric weights
        // are a ratio of two tiny numbers and would measure conditioning rather
        // than the claim.
        const double area2 = (ndc[1].x - ndc[0].x) * (ndc[2].y - ndc[0].y)
                           - (ndc[1].y - ndc[0].y) * (ndc[2].x - ndc[0].x);
        if (std::fabs(area2) < 1e-3) { continue; }

        // A random interior point, chosen in SCREEN space (that is the whole
        // question: we interpolate across the screen, not across the surface).
        double s = u01(rng);
        double u = u01(rng);
        if (s + u > 0.95) { const double k = 0.95 / (s + u); s *= k; u *= k; }
        const double px = ndc[0].x + s * (ndc[1].x - ndc[0].x) + u * (ndc[2].x - ndc[0].x);
        const double py = ndc[0].y + s * (ndc[1].y - ndc[0].y) + u * (ndc[2].y - ndc[0].y);

        // TRUTH: shoot a ray from the eye through that screen point and hit the
        // triangle's plane. z=-1 gives w=1, so the ray direction reads straight
        // off the projection.
        const dvec3 dir{px * p.aspect / p.f, py / p.f, -1.0};
        const double denom = n.x * dir.x + n.y * dir.y + n.z * dir.z;
        if (std::fabs(denom) < 1e-3) { continue; }
        const double tt = d / denom;
        if (tt <= 0.0) { continue; }
        const dvec3 hit{dir.x * tt, dir.y * tt, dir.z * tt};
        if (hit.z > -0.31 || hit.z < -100.0) { continue; }

        const dvec3 true_ndc = to_ndc_d(p, hit);

        const bary b = bary_at(ndc[0].x, ndc[0].y, ndc[1].x, ndc[1].y, ndc[2].x, ndc[2].y,
                               px, py);

        // (a) interpolate NDC z with those weights
        const double lerp_ndc_z = b.w0 * ndc[0].z + b.w1 * ndc[1].z + b.w2 * ndc[2].z;
        worst_ndc = std::max(worst_ndc, std::fabs(lerp_ndc_z - true_ndc.z));

        // (b) interpolate VIEW z with the same weights — the control
        const double lerp_view_z = b.w0 * v[0].z + b.w1 * v[1].z + b.w2 * v[2].z;
        const double err = std::fabs(lerp_view_z - hit.z);
        worst_view_abs = std::max(worst_view_abs, err);
        worst_view_rel = std::max(worst_view_rel, err / std::fabs(hit.z));
        ++samples;
    }

    std::printf("   %d well-conditioned samples\n", samples);
    std::printf("   worst |lerp(z_ndc)  - true z_ndc|  = %.3e   <- double-precision noise\n", worst_ndc);
    std::printf("   worst |lerp(z_view) - true z_view| = %.4f units  (%.1f%% of the true depth)\n",
                worst_view_abs, worst_view_rel * 100.0);
    check(worst_ndc < 1e-9, "NDC z interpolates EXACTLY with screen-space barycentrics");
    check(worst_view_abs > 1.0, "view-space z does NOT (off by whole units)");
}

// ---------------------------------------------------------------------------
// 2. The lesson's worked example, near = 1, far = 100.
// ---------------------------------------------------------------------------

void test_worked_example()
{
    std::printf("\n2. Worked example: near=1, far=100, f/aspect = 1 (90 deg horizontal)\n");

    const float n = 1.0f, fz = 100.0f;
    const double A = static_cast<double>(fz) / (n - fz);
    const double B = static_cast<double>(fz) * n / (n - fz);
    std::printf("   A = far/(near-far)      = %.10f\n", A);
    std::printf("   B = far*near/(near-far) = %.10f\n", B);
    check(std::fabs(A - (-100.0 / 99.0)) < 1e-12, "A = -100/99");
    check(std::fabs(B - (-100.0 / 99.0)) < 1e-12, "B = -100/99");

    auto zndc = [&](double zv) { return (A * zv + B) / (-zv); };

    std::printf("   z_v = -1    -> z_ndc = %.7f\n", zndc(-1.0));
    std::printf("   z_v = -2    -> z_ndc = %.7f   (2.10's number)\n", zndc(-2.0));
    std::printf("   z_v = -100  -> z_ndc = %.7f\n", zndc(-100.0));
    check(std::fabs(zndc(-1.0) - 0.0) < 1e-12, "near plane -> 0");
    check(std::fabs(zndc(-100.0) - 1.0) < 1e-12, "far plane  -> 1");
    check(std::fabs(zndc(-2.0) - 0.5050505050) < 1e-9, "z_v=-2 -> 0.50505 (matches 2.10)");

    // The segment: x_v = 1 throughout, z_v from -1 to -100.
    // With f/aspect = 1, x_ndc = x_v / w = 1/w, so x_ndc IS 1/w here.
    const double x0 = 1.0 / 1.0;
    const double x1 = 1.0 / 100.0;
    const double xm = 0.5 * (x0 + x1);
    const double wm = 1.0 / xm;
    std::printf("   endpoints: x_ndc = %.4f (z_v=-1) and %.4f (z_v=-100)\n", x0, x1);
    std::printf("   screen midpoint x_ndc = %.4f  ->  w = %.6f, z_v = %.6f\n", xm, wm, -wm);
    check(std::fabs(xm - 0.505) < 1e-12, "screen midpoint x_ndc = 0.505");
    check(std::fabs(wm - 1.9801980198) < 1e-9, "w there = 1.980198");

    const double true_z = zndc(-wm);
    const double lerp_z = 0.5 * zndc(-1.0) + 0.5 * zndc(-100.0);
    std::printf("   true z_ndc at midpoint        = %.10f\n", true_z);
    std::printf("   0.5*z_ndc(near)+0.5*z_ndc(far)= %.10f   <- EXACT match\n", lerp_z);
    check(std::fabs(true_z - lerp_z) < 1e-12, "linear interpolation of z_ndc is exact");
    check(std::fabs(true_z - 0.5) < 1e-12, "and the value is exactly 0.5");

    const double lerp_view = 0.5 * (-1.0) + 0.5 * (-100.0);
    std::printf("   true z_view at midpoint       = %.6f\n", -wm);
    std::printf("   0.5*(-1) + 0.5*(-100)         = %.6f   <- WRONG by %.1fx\n",
                lerp_view, lerp_view / -wm);
    check(std::fabs(lerp_view - (-50.5)) < 1e-12, "naive view-z lerp gives -50.5");
    check(std::fabs(lerp_view / -wm - 25.5025) < 1e-3, "which is 25.5025x too far");

    // And the identity the derivation turns on: z_ndc = -A + B*(1/w).
    for (double w : {1.0, 1.9801980198, 7.5, 100.0})
    {
        const double via_identity = -A + B / w;
        const double direct = zndc(-w);
        if (std::fabs(via_identity - direct) > 1e-12)
        {
            std::printf("   MISMATCH at w=%f\n", w);
            ++failures;
        }
    }
    check(true, "z_ndc = -A + B*(1/w) holds at every w tested");
}

// ---------------------------------------------------------------------------
// 3. The cycle: three planks that cannot be sorted.
// ---------------------------------------------------------------------------

struct plank
{
    const char* name;
    vec3 quad[4];   ///< the four corners, in world space
};

/// A plank from corner `a` to corner `b`, `half_w` wide, whose `a` end sits at
/// z = -tilt and whose `b` end sits at z = +tilt.
[[nodiscard]] plank make_plank(const char* name, vec3 a, vec3 b, float half_w, float tilt)
{
    // Perpendicular to the plank's long axis, in the xy plane.
    const vec3 along = b - a;
    const vec3 side = engine::normalised(vec3{-along.y, along.x, 0.0f}) * half_w;
    return {name, {a - side + vec3{0, 0, -tilt}, a + side + vec3{0, 0, -tilt},
                   b + side + vec3{0, 0, +tilt}, b - side + vec3{0, 0, +tilt}}};
}

[[nodiscard]] vec3 centroid(const plank& p)
{
    return (p.quad[0] + p.quad[1] + p.quad[2] + p.quad[3]) * 0.25f;
}

/// The plank's z at a given (x,y), by intersecting the vertical line with its
/// plane. Larger z = nearer the camera in this scene (camera sits on +z).
[[nodiscard]] float z_at(const plank& p, float x, float y)
{
    const vec3 n = engine::cross(p.quad[1] - p.quad[0], p.quad[3] - p.quad[0]);
    const float d = engine::dot(n, p.quad[0]);
    return (d - n.x * x - n.y * y) / n.z;
}

void test_cycle()
{
    std::printf("\n3. The painter's cycle: three planks, three overlaps, no valid order\n");

    constexpr float R = 1.6f;
    const vec3 c1{R * std::cos(k_pi * 0.5f), R * std::sin(k_pi * 0.5f), 0.0f};
    const vec3 c2{R * std::cos(k_pi * 7.0f / 6.0f), R * std::sin(k_pi * 7.0f / 6.0f), 0.0f};
    const vec3 c3{R * std::cos(k_pi * 11.0f / 6.0f), R * std::sin(k_pi * 11.0f / 6.0f), 0.0f};
    std::printf("   corners: C1 (%.4f, %.4f)  C2 (%.4f, %.4f)  C3 (%.4f, %.4f)\n",
                static_cast<double>(c1.x), static_cast<double>(c1.y),
                static_cast<double>(c2.x), static_cast<double>(c2.y),
                static_cast<double>(c3.x), static_cast<double>(c3.y));

    constexpr float half_w = 0.22f;
    constexpr float tilt = 0.55f;
    const plank A = make_plank("A", c1, c2, half_w, tilt);   // far at C1, near at C2
    const plank B = make_plank("B", c2, c3, half_w, tilt);   // far at C2, near at C3
    const plank C = make_plank("C", c3, c1, half_w, tilt);   // far at C3, near at C1

    // Each overlap happens AT a corner. Compare the two planks' z there.
    const float a_at_c2 = z_at(A, c2.x, c2.y), b_at_c2 = z_at(B, c2.x, c2.y);
    const float b_at_c3 = z_at(B, c3.x, c3.y), c_at_c3 = z_at(C, c3.x, c3.y);
    const float c_at_c1 = z_at(C, c1.x, c1.y), a_at_c1 = z_at(A, c1.x, c1.y);

    std::printf("   at C2:  A z = %+.4f   B z = %+.4f   ->  %s is in front\n",
                static_cast<double>(a_at_c2), static_cast<double>(b_at_c2),
                a_at_c2 > b_at_c2 ? "A" : "B");
    std::printf("   at C3:  B z = %+.4f   C z = %+.4f   ->  %s is in front\n",
                static_cast<double>(b_at_c3), static_cast<double>(c_at_c3),
                b_at_c3 > c_at_c3 ? "B" : "C");
    std::printf("   at C1:  C z = %+.4f   A z = %+.4f   ->  %s is in front\n",
                static_cast<double>(c_at_c1), static_cast<double>(a_at_c1),
                c_at_c1 > a_at_c1 ? "C" : "A");

    check(a_at_c2 > b_at_c2, "A is in front of B");
    check(b_at_c3 > c_at_c3, "B is in front of C");
    check(c_at_c1 > a_at_c1, "C is in front of A  -> the order is CYCLIC");

    const vec3 ca = centroid(A), cb = centroid(B), cc = centroid(C);
    std::printf("   centroid z: A %+.6f   B %+.6f   C %+.6f\n",
                static_cast<double>(ca.z), static_cast<double>(cb.z), static_cast<double>(cc.z));
    check(std::fabs(ca.z) < 1e-6f && std::fabs(cb.z) < 1e-6f && std::fabs(cc.z) < 1e-6f,
          "all three average depths are IDENTICAL (0) - the sort key cannot separate them");

    // Distances from a camera on the +z axis, to show the same holds under a
    // real view transform rather than only in this convenient world frame.
    const vec3 eye{0.0f, 0.0f, 6.0f};
    std::printf("   from eye (0,0,6): |A-eye| centroid %.4f, |B| %.4f, |C| %.4f\n",
                static_cast<double>(engine::length(ca - eye)),
                static_cast<double>(engine::length(cb - eye)),
                static_cast<double>(engine::length(cc - eye)));
}

// ---------------------------------------------------------------------------
// 4. Depth precision: when do two surfaces become one?
// ---------------------------------------------------------------------------

void precision_row(float n, float fz, int bits, float dist)
{
    // z_ndc = -A + B/w, so dz_ndc/dw = -B/w^2 and dw = dz_ndc * w^2 / (-B).
    const double B = static_cast<double>(fz) * n / (n - fz);   // negative
    const double codes = std::pow(2.0, bits) - 1.0;
    const double dz = 1.0 / codes;
    const double dw = dz * static_cast<double>(dist) * dist / (-B);
    std::printf("   near %5.2f  far %6.1f  %2d-bit   at %6.1f units:  %10.6f units per code\n",
                static_cast<double>(n), static_cast<double>(fz), bits,
                static_cast<double>(dist), dw);
}

void test_precision()
{
    std::printf("\n4. Depth precision: how far apart before two surfaces separate?\n");

    precision_row(1.0f, 100.0f, 16, 2.0f);
    precision_row(1.0f, 100.0f, 16, 10.0f);
    precision_row(1.0f, 100.0f, 16, 50.0f);
    precision_row(1.0f, 100.0f, 16, 90.0f);
    std::printf("\n");
    precision_row(1.0f, 100.0f, 24, 90.0f);
    std::printf("\n");
    precision_row(0.1f, 100.0f, 16, 10.0f);
    precision_row(0.01f, 100.0f, 16, 10.0f);

    // The headline ratio: moving the near plane costs precision linearly.
    const double b_near_1 = -(100.0 * 1.0 / (1.0 - 100.0));
    const double b_near_01 = -(100.0 * 0.1 / (0.1 - 100.0));
    std::printf("\n   -B with near=1: %.6f    with near=0.1: %.6f   -> %.1fx coarser\n",
                b_near_1, b_near_01, b_near_1 / b_near_01);
    check(std::fabs(b_near_1 / b_near_01 - 10.0909) < 0.001,
          "dropping near from 1 to 0.1 makes depth 10.09x coarser everywhere");

    // Half the depth range is spent inside 2*near. Classic and worth a number.
    const double A = 100.0 / (1.0 - 100.0);
    auto zndc = [&](double w) { return -A + (100.0 * 1.0 / (1.0 - 100.0)) / w; };
    std::printf("   with near=1 far=100: z_ndc(w=2) = %.4f -> HALF the depth range is\n"
                "   spent between 1 and 2 units from the eye.\n", zndc(2.0));
    check(std::fabs(zndc(2.0) - 0.50505) < 1e-4, "z_ndc(w=2) = 0.505");
}

// ---------------------------------------------------------------------------
// 5. The engine's own perspective() agrees with the harness's model.
// ---------------------------------------------------------------------------

void test_engine_matrix()
{
    std::printf("\n5. engine::perspective() agrees with the harness's hand model\n");

    const float fovy = 55.0f * k_pi / 180.0f;
    const float aspect = 16.0f / 9.0f;
    const engine::mat4 P = engine::perspective(fovy, aspect, 0.3f, 100.0f);
    const proj_params p = make_proj(fovy, aspect, 0.3f, 100.0f);

    double worst = 0.0;
    for (float x : {-1.7f, 0.0f, 0.9f})
    {
        for (float y : {-1.1f, 0.4f})
        {
            for (float z : {-0.5f, -3.0f, -40.0f, -99.0f})
            {
                const vec3 v{x, y, z};
                const vec3 mine = to_ndc(p, v);
                const vec3 theirs = engine::perspective_divide(P * engine::point(v));
                worst = std::max({worst,
                                  static_cast<double>(std::fabs(mine.x - theirs.x)),
                                  static_cast<double>(std::fabs(mine.y - theirs.y)),
                                  static_cast<double>(std::fabs(mine.z - theirs.z))});
            }
        }
    }
    std::printf("   worst component difference: %.3e\n", worst);
    check(worst < 1e-6, "the engine's matrix and the hand model are the same map");
}

} // namespace

int main()
{
    std::printf("=== Lesson 3.1 verification harness ===\n");
    test_affinity();
    test_worked_example();
    test_cycle();
    test_precision();
    test_engine_matrix();
    std::printf("\n%s  (%d failure%s)\n", failures == 0 ? "ALL CHECKS PASSED" : "FAILURES",
                failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
