// engine/include/engine/math/mat4.hpp — a 3x3 in the corner, and a fourth column that now works.
//
// Lesson 2.5 proved that no matrix can translate: every linear transformation
// sends the origin to the origin. Lesson 2.6 built this file, put a translation
// in the fourth column, and watched it do absolutely nothing.
//
// Lesson 2.7 fixed that, and it is worth being precise about HOW, because the
// answer is not what people expect: **not one line of arithmetic in this file
// changed.** `operator*` below is byte for byte the function Lesson 2.6 wrote.
// What changed is the fourth component of the vectors handed to it.
//
//     w = 1   a POSITION  -> the fourth column is added in full  -> it translates
//     w = 0   a DIRECTION -> the fourth column is multiplied by 0 -> it does not
//
// Both are correct, and neither is a special case: translation should move a
// position and should not move a direction, and one number in the input selects
// between them. Lesson 2.7 §3.2.

#pragma once

#include <engine/math/mat3.hpp>
#include <engine/math/vec4.hpp>

#include <cmath>   // std::tan, in perspective()

namespace engine {

/// A 4x4 matrix, stored as its four columns.
///
/// Same shape as `mat2` and `mat3`: columns are the images of the basis vectors,
/// storage is column-major because the columns are the meaningful objects, and
/// the sixteen floats sit in memory as `c0.x, c0.y, c0.z, c0.w, c1.x, …`.
///
/// That layout is not only ours. It is what SDL_GPU and HLSL constant buffers
/// expect, which is why Module 4 will be able to upload one of these with a plain
/// `memcpy` and no transpose at the boundary — the single most common place for a
/// transform to get flipped exactly once.
struct mat4
{
    vec4 c0{1.0f, 0.0f, 0.0f, 0.0f};
    vec4 c1{0.0f, 1.0f, 0.0f, 0.0f};
    vec4 c2{0.0f, 0.0f, 1.0f, 0.0f};
    vec4 c3{0.0f, 0.0f, 0.0f, 1.0f};

    [[nodiscard]] static constexpr mat4 identity() { return {}; }

    /// Element in written notation: `at(row, col)`, both 0-based.
    [[nodiscard]] constexpr float at(int row, int col) const
    {
        const vec4 column = (col == 0) ? c0 : (col == 1) ? c1 : (col == 2) ? c2 : c3;
        return (row == 0) ? column.x : (row == 1) ? column.y
             : (row == 2) ? column.z : column.w;
    }
};

// ---- Building ------------------------------------------------------------------

/// Put a 3x3 in the top-left corner and leave the rest as the identity.
///
/// The three original columns gain a fourth component of 0, and a fourth column
/// arrives as `(0, 0, 0, 1)`. Both are forced: any other fourth component on the
/// first three columns would corrupt `w` as a side effect of rotating, and any
/// other fourth column would translate when we asked only to rotate.
///
/// That bottom row of `(0, 0, 0, 1)` is what makes `w` survive the trip — see
/// `affine()` below, and Lesson 2.7 §3.3.
[[nodiscard]] constexpr mat4 to_mat4(const mat3& m)
{
    return {to_vec4(m.c0, 0.0f),
            to_vec4(m.c1, 0.0f),
            to_vec4(m.c2, 0.0f),
            {0.0f, 0.0f, 0.0f, 1.0f}};
}

// ---- Applying and composing ------------------------------------------------------

/// Transform a vector: the same recipe, one term wider again.
///
/// Look carefully at the last term. `c3` is multiplied by `v.w`, and that single
/// multiplication is the whole of homogeneous coordinates:
///
///   - a **position** carries `w = 1`, so `c3 * 1` adds the fourth column in
///     full — which is exactly "add a constant offset", i.e. a translation;
///   - a **direction** carries `w = 0`, so `c3 * 0` contributes nothing and the
///     direction is rotated and scaled but never moved.
///
/// One function, no branch, no special case. The type of the thing being
/// transformed is carried *in the thing itself*, and the arithmetic reads it.
///
/// **This function is unchanged since Lesson 2.6.** It was always correct; what
/// was missing was a reason for `w` to be anything in particular.
[[nodiscard]] constexpr vec4 operator*(const mat4& m, vec4 v)
{
    return m.c0 * v.x + m.c1 * v.y + m.c2 * v.z + m.c3 * v.w;
}

/// Compose. `A * B` still means apply B first — the argument never depended on
/// the size.
[[nodiscard]] constexpr mat4 operator*(const mat4& a, const mat4& b)
{
    return {a * b.c0, a * b.c1, a * b.c2, a * b.c3};
}

// ---- Comparison -------------------------------------------------------------------

[[nodiscard]] constexpr bool operator==(const mat4& a, const mat4& b)
{
    return a.c0 == b.c0 && a.c1 == b.c1 && a.c2 == b.c2 && a.c3 == b.c3;
}
[[nodiscard]] constexpr bool operator!=(const mat4& a, const mat4& b) { return !(a == b); }

// ---- Affine transformations ------------------------------------------------------

/// Move everything by `t`. The transformation Lessons 2.5 and 2.6 could not express.
///
/// The linear part is the identity — nothing is rotated or scaled — and the offset
/// sits in the fourth column, where it is multiplied by `w`. Applied to a position
/// it adds `t`; applied to a direction it does nothing at all.
[[nodiscard]] constexpr mat4 translation(vec3 t)
{
    return {{1.0f, 0.0f, 0.0f, 0.0f},
            {0.0f, 1.0f, 0.0f, 0.0f},
            {0.0f, 0.0f, 1.0f, 0.0f},
            to_vec4(t, 1.0f)};
}

/// A linear transformation followed by a translation — a full **affine** transform.
///
/// This is the shape of essentially every transform in a scene: rotate and scale
/// the model, then put it where it belongs. Building it as
/// `translation(t) * to_mat4(linear)` gives the same answer; this spells it out so
/// the structure is visible, and so nobody has to remember which order those two
/// go in.
///
/// **The bottom row stays `(0, 0, 0, 1)`, and that is load-bearing.** It is what
/// makes the transformed `w` equal the original `w` — the last component of the
/// result is `0*x + 0*y + 0*z + 1*w`. So a position comes out as a position, a
/// direction comes out as a direction, and this survives any amount of composing:
/// multiply two matrices with that bottom row and the product has it too.
/// Lesson 2.7 §3.3 proves it; a matrix that breaks it is a projection, and that is
/// Lesson 2.10.
[[nodiscard]] constexpr mat4 affine(const mat3& linear, vec3 t)
{
    return {to_vec4(linear.c0, 0.0f),
            to_vec4(linear.c1, 0.0f),
            to_vec4(linear.c2, 0.0f),
            to_vec4(t, 1.0f)};
}

/// The offset an affine transform applies — i.e. where it sends the origin.
///
/// Reading it back out is a one-liner because it is simply the fourth column, and
/// it is worth having a name for: "where does this transform put the origin" is
/// the question you ask when a scene graph has gone wrong.
[[nodiscard]] constexpr vec3 translation_of(const mat4& m) { return xyz(m.c3); }

// ---- The view matrix -------------------------------------------------------

/// The view matrix for a camera at `eye`, looking at `target`, with `up_hint`
/// telling it which way is up. Takes world-space coordinates to VIEW space, where
/// the camera sits at the origin looking down its own −z axis.
///
/// This is `view_from_world`, and the one idea behind it (Lesson 2.9) is that a
/// camera is just another object with a placement: it has a `world_from_camera`
/// matrix like anything else, and looking *through* it means undoing that
/// placement. **The view matrix is the inverse of the camera's model matrix.**
///
/// We never call a general 4×4 inverse, because a camera has no size — its
/// placement is a rotation `R` (columns `right, up, backward`) plus a translation
/// `eye`, and the inverse of such a rigid transform is written down directly:
/// `R` is orthonormal, so its inverse is its transpose, and the whole inverse is
/// `affine(transpose(R), −transpose(R)·eye)`. Spelling that out, row `k` of the
/// result is camera-axis `k` followed by `−(axis · eye)` — which is exactly
/// "measure the world point along each camera axis, relative to the eye". That is
/// the construction below, stored column-major so the columns read as written.
///
/// The `−z forward` convention (conventions.html) is why `backward = eye − target`
/// rather than the reverse: the camera looks down `−z`, so its `+z` axis points
/// back toward the viewer. Lesson 2.9 §3.4 derives every sign.
[[nodiscard]] inline mat4 look_at(vec3 eye, vec3 target, vec3 up_hint)
{
    // The camera's own axes, in world space. `backward` points from the target
    // back to the eye; `right` is perpendicular to both up and backward; `up` is
    // recomputed so the three are exactly orthonormal even if `up_hint` was not
    // perpendicular to the look direction.
    const vec3 backward = normalised(eye - target);
    const vec3 right    = normalised(cross(up_hint, backward));
    const vec3 up       = cross(backward, right);   // already unit; no normalise needed

    // Stored column-major. The three rotation rows are the camera axes; the
    // fourth column is −(axis · eye) per row, which is the −transpose(R)·eye that
    // the rigid-inverse derivation produced.
    return {{right.x, up.x, backward.x, 0.0f},
            {right.y, up.y, backward.y, 0.0f},
            {right.z, up.z, backward.z, 0.0f},
            {-dot(right, eye), -dot(up, eye), -dot(backward, eye), 1.0f}};
}

/// Undo a RIGID placement — a rotation and a translation, with no scale.
///
/// **This is `look_at`'s derivation, extracted so a camera can be an object
/// rather than a special case** (Lesson 5.9). `look_at` takes an eye and a
/// target because in Module 2 that was the only way to place a camera; once a
/// camera is an entity with a `transform`, its placement already exists as a
/// matrix and the view matrix is simply that matrix inverted.
///
/// The same argument as in `look_at` applies, and it is why there is still no
/// general 4×4 inverse in this file: for `M = affine(R, t)` with `R`
/// orthonormal, the inverse is written down directly —
///
///     M⁻¹ = affine(Rᵀ, −Rᵀ·t)
///
/// — which is nine multiplies for the transpose (free, it is a relabelling) and
/// nine more for the offset. A general inverse would be forty-odd and would
/// answer a question we never ask.
///
/// **The precondition is real and is not checked here**: `linear_of(m)` must be
/// orthonormal. A camera with a scale is not a thing (it would change the field
/// of view by changing the units), and a camera with a *non-uniform* scale would
/// make this function silently return something that is not an inverse. Lesson
/// 5.9's camera code asserts orthonormality at the one place it matters, in a
/// debug build, rather than paying for the check on every frame of every build.
///
/// Round-trip identity, which is what verify_59 §D checks:
/// `rigid_inverse(affine(R, eye))` equals `look_at(eye, eye − R·ẑ, R·ŷ)`.
/// Is `m` a rigid placement — a rotation and a translation, with no scale, shear
/// or reflection?
///
/// The precondition `rigid_inverse` cannot afford to check on every call, offered
/// so that the one place it matters (a camera, Lesson 5.9) can assert it in a
/// debug build. Three columns of unit length, mutually perpendicular; the
/// tolerance is generous because these matrices are composed from other matrices
/// and a chain sixteen deep accumulates real error.
///
/// A reflection passes this test and is not a rotation — its determinant is −1.
/// Left out on purpose: a reflected camera is a legitimate thing (a mirror), the
/// inverse is still correct for it, and the check exists to catch SCALE.
[[nodiscard]] inline bool is_rigid(const mat4& m, float tolerance = 1e-3f)
{
    const vec3 c0{m.c0.x, m.c0.y, m.c0.z};
    const vec3 c1{m.c1.x, m.c1.y, m.c1.z};
    const vec3 c2{m.c2.x, m.c2.y, m.c2.z};

    const float lengths = std::fabs(dot(c0, c0) - 1.0f) + std::fabs(dot(c1, c1) - 1.0f)
                        + std::fabs(dot(c2, c2) - 1.0f);
    const float angles = std::fabs(dot(c0, c1)) + std::fabs(dot(c0, c2))
                       + std::fabs(dot(c1, c2));
    return lengths + angles < tolerance;
}

/// The inverse of a matrix that only turns and moves (`is_rigid`): transpose the turn, and move back in the turned space
/// (2.9). Much cheaper than `inverse_affine`, and wrong as soon as there is a scale.
[[nodiscard]] constexpr mat4 rigid_inverse(const mat4& m)
{
    // Rows of the result's linear part are the columns of the original's — that
    // is what a transpose is, and writing it out beats calling one so the
    // fourth component of each column stays visibly 0.
    const vec3 c0{m.c0.x, m.c0.y, m.c0.z};
    const vec3 c1{m.c1.x, m.c1.y, m.c1.z};
    const vec3 c2{m.c2.x, m.c2.y, m.c2.z};
    const vec3 t{m.c3.x, m.c3.y, m.c3.z};

    return {{c0.x, c1.x, c2.x, 0.0f},
            {c0.y, c1.y, c2.y, 0.0f},
            {c0.z, c1.z, c2.z, 0.0f},
            {-dot(c0, t), -dot(c1, t), -dot(c2, t), 1.0f}};
}

// ---- The projection matrix -------------------------------------------------

/// A perspective projection. Takes view-space coordinates to CLIP space, where a
/// later divide by `w` (the perspective divide, `perspective_divide` in vec4.hpp)
/// produces normalized device coordinates.
///
/// This is the matrix Lesson 2.10 derives, and the derivation is entirely similar
/// triangles: a point at view-space depth `-z` in front of the camera projects
/// onto a plane by scaling with `1/(-z)`, so distant things shrink. The matrix
/// does not do that divide — it cannot, a matrix is linear — it instead **writes
/// `-z` into `w`**, and the divide happens afterwards. That is the whole trick,
/// and it is why `w` finally stops being 1 here (Lesson 2.7's third case).
///
/// The output matches SDL_GPU's clip space exactly, verified against the
/// Conventions page, so the Module 4 port is an API change and not a maths change:
///
///   - `x`, `y` land in `[-1, 1]` after the divide (`+y` up, no flip here — the
///     framebuffer's `+y`-down flip is the viewport's job, Lesson 2.11);
///   - `z` lands in `[0, 1]`, with `0` at the near plane and `1` at the far plane
///     (this is the D3D/Vulkan/Metal depth range SDL_GPU uses, NOT OpenGL's
///     `[-1, 1]`);
///   - view space is right-handed and clip space is left-handed, and **this matrix
///     is where that handedness flip happens** (Conventions §5).
///
/// @param fovy_radians  vertical field of view, top to bottom, in radians.
/// @param aspect        viewport width / height. Bakes the wider-than-tall shape
///                      into `x` so a square renders square on a 16:9 view.
/// @param near_z        distance to the near plane, > 0. Depth `0` maps here.
/// @param far_z         distance to the far plane, > near. Depth `1` maps here.
[[nodiscard]] inline mat4 perspective(float fovy_radians, float aspect,
                                      float near_z, float far_z)
{
    // f = cot(fovy/2): the "focal length". At the top edge of the frustum
    // y/(-z) = tan(fovy/2), so f * that = 1, i.e. the edge lands exactly on the
    // NDC boundary. Lesson 2.10 §3.3.
    const float f = 1.0f / std::tan(fovy_radians * 0.5f);

    // Depth remap. We need z_ndc = (A*z + B)/(-z) to be 0 at z = -near and 1 at
    // z = -far; solving those two gives A and B. The range is negative because
    // near < far, and both A and B carry that sign. Lesson 2.10 §3.5.
    const float range = near_z - far_z;   // < 0
    const float A = far_z / range;              // = -far / (far - near)
    const float B = far_z * near_z / range;     // = -far*near / (far - near)

    // Column-major, so each brace group is a COLUMN. Written as rows this is
    //   | f/aspect   0    0    0 |
    //   |    0       f    0    0 |
    //   |    0       0    A    B |
    //   |    0       0   -1    0 |
    // and the -1 in the bottom row is what copies -z into w.
    return {{f / aspect, 0.0f, 0.0f,  0.0f},
            {0.0f,       f,    0.0f,  0.0f},
            {0.0f,       0.0f, A,    -1.0f},
            {0.0f,       0.0f, B,     0.0f}};
}

/// An **orthographic** projection: the box `[l, r] x [b, t] x [-near, -far]` in
/// view space, mapped onto the same clip cube `perspective` targets.
///
/// Lesson 6.8, and it arrives because a **directional light has no position**. A
/// shadow map is a depth buffer rendered from the light, and the sun's rays are
/// parallel — there is no eye for them to converge on, so there is no `fovy` to
/// ask for and no `1/(-z)` to divide by. What replaces the pyramid is a **box**,
/// and a box maps onto the clip cube by scale-and-offset alone.
///
/// **THE DERIVATION IS ONE LINE PER AXIS, and it is remapping an interval.** For
/// x we need `l -> -1` and `r -> +1`. Any map taking one interval to another
/// affinely is "subtract the start, divide by the width, scale to the new width,
/// add the new start":
///
///     x_ndc = 2 * (x - l) / (r - l) - 1
///           = (2 / (r - l)) * x  -  (r + l) / (r - l)
///
/// which is a multiply and an add, so it fits in a matrix row with no `w` trick
/// at all. y is identical. z is the one that carries our conventions: the near
/// plane sits at `z = -near` and must land at **0**, the far plane at `z = -far`
/// and must land at **1** (conventions §4 — SDL_GPU's depth range, not OpenGL's):
///
///     z_ndc = (-z - near) / (far - near)
///           = (-1 / (far - near)) * z  -  near / (far - near)
///
/// The bottom row stays `(0, 0, 0, 1)`, so **`w` comes out 1** and the divide
/// that follows is the identity. That single fact is worth more than the matrix:
/// it means everything downstream of an orthographic projection is **affine in
/// the world position**, which is why §5 can recover a fragment's light-space
/// coordinate from its interpolated world position for free, and why §4's depth
/// precision is *uniform* here where `perspective` crowds it all against the near
/// plane.
///
/// **Worked example** (Lesson 6.8 §3.4). A 10-unit-wide box, `l = -5, r = 5,
/// b = -5, t = 5, near = 1, far = 21`. Then `2/(r-l) = 0.2`, `(r+l)/(r-l) = 0`,
/// and the depth row is `-1/20` with offset `-1/20`. The view-space point
/// `(2.5, 0, -6)` maps to `x_ndc = 0.5`, `z_ndc = (6 - 1)/20 = 0.25` — a quarter
/// of the way through the box, which is exactly where 6 is between 1 and 21.
/// Push the same point through `perspective` and the depth comes out 0.792.
///
/// @param l,r  left and right edges of the box, in view space.
/// @param b,t  bottom and top edges.
/// @param near_z distance to the near plane, along -z. May be negative: an
///        orthographic box has no divide, so nothing forbids the near plane
///        being *behind* the eye, and a light fitted to a scene routinely wants
///        that. `perspective` cannot say the same.
/// @param far_z distance to the far plane. Must differ from `near_z`.
[[nodiscard]] inline mat4 orthographic(float l, float r, float b, float t,
                                       float near_z, float far_z)
{
    const float rl = r - l;
    const float tb = t - b;
    const float fn = far_z - near_z;

    // Written as rows this is
    //   | 2/(r-l)     0        0      -(r+l)/(r-l) |
    //   |    0     2/(t-b)     0      -(t+b)/(t-b) |
    //   |    0        0    -1/(f-n)     -n/(f-n)   |
    //   |    0        0        0             1     |
    // and the bottom row is the whole difference from `perspective`: no -1, so
    // no `w`, so no divide.
    return {{2.0f / rl, 0.0f,      0.0f,        0.0f},
            {0.0f,      2.0f / tb, 0.0f,        0.0f},
            {0.0f,      0.0f,      -1.0f / fn,  0.0f},
            {-(r + l) / rl, -(t + b) / tb, -near_z / fn, 1.0f}};
}

// ---- The linear part, and the matrix that transforms normals -----------------

/// The upper-left 3x3: everything the transform does that is **not** translation.
///
/// A 4x4 affine matrix is a 3x3 linear map plus an offset (`affine()`, above).
/// Directions — normals, tangents, velocities — are unaffected by the offset, which
/// is exactly what the `w = 0` convention of Lesson 2.7 encodes. Pulling the 3x3 out
/// says the same thing in the type system: the result cannot be translated, because
/// there is nowhere left to put a translation.
[[nodiscard]] constexpr mat3 linear_of(const mat4& m)
{
    return {xyz(m.c0), xyz(m.c1), xyz(m.c2)};
}

/// The matrix that transforms **normals**, given a model matrix. Lesson 3.6.
///
/// This is the first result in the course where the obvious answer is wrong, and it
/// is worth carrying the reason rather than the formula.
///
/// A normal is not an arrow drawn on the surface — it is defined by a *relationship*:
/// it is perpendicular to every tangent. Transform the surface and that relationship
/// is what has to survive. So write it down. If tangents go to `M·t` and normals go
/// to `X·n` for some matrix `X` we are looking for, we need
///
///     (M·t) · (X·n) = 0   whenever   t · n = 0
///
/// A dot product is `aᵀb`, so the left side is `tᵀ Mᵀ X n`. That equals `tᵀ n` for
/// every `t` exactly when `Mᵀ X = I`, which gives
///
///     X = (Mᵀ)⁻¹ = (M⁻¹)ᵀ        the INVERSE TRANSPOSE
///
/// **When it does not matter.** For a pure rotation `R`, the inverse is the
/// transpose, so `X = (Rᵀ)ᵀ = R` — the normal matrix *is* the model matrix. For a
/// uniform scale `sR` it comes out as `(1/s)R`, which points the same way and we
/// normalise anyway. So the whole issue is invisible until a **non-uniform** scale
/// appears, at which point normals tilt the wrong way and lighting is quietly wrong
/// on exactly the objects that have been squashed. Engines that know their scales
/// are uniform legitimately skip this; engines that assume it get bug reports.
///
/// Translation is dropped before inverting, which is not an approximation: a normal
/// has no position, and including the offset would ask what happens when you move a
/// direction.
[[nodiscard]] inline mat3 normal_matrix(const mat4& model)
{
    return transpose(inverse(linear_of(model)));
}

// There is deliberately no `determinant` or `inverse` for the full 4x4 here.
//
// Both exist for 4x4 matrices and both are considerably more work than the 3x3
// versions — and nothing in this course has needed either yet. When an inverse is
// finally wanted (Lesson 2.9's view matrix), it will be for a matrix of a very
// specific structured form whose inverse can be written down directly and far more
// cheaply than the general formula. Writing the general one now would mean
// carrying, testing and trusting a large piece of code on the chance it is useful,
// which is how maths libraries get big without getting better.

} // namespace engine
