// engine/include/engine/gfx/image.hpp — pixels, decoded from a file somebody else's tool wrote.
//
// Lesson 4.7, and the first third-party code in this project that is not SDL.
//
// WHY WE DO NOT HAND-ROLL THIS, stated once and meant. Everything else in this
// course that could be written has been: the maths, the rasterizer, the OBJ
// parser, the ECS to come. An image decoder is different in KIND, and the
// difference is not difficulty. A baseline PNG decoder is an afternoon. PNG in
// the wild is DEFLATE plus five per-scanline filter modes plus Adam7 interlacing
// plus sixteen-bit channels plus palettes plus tRNS transparency plus gamma and
// colour-profile chunks — and a decoder that handles only the files you happened
// to test is worse than none, because it fails on a user's asset rather than
// yours. There is nothing about the ENGINE in the fifth filter mode.
//
// Compare with `parse_obj` (Lesson 3.5), which we DID write. OBJ is a line-based
// text format whose difficulty is entirely in the thing the course is about —
// the mismatch between how a file describes a vertex and how hardware fetches
// one. That is the test for hand-rolling: is the hard part the SUBJECT?
//
// WHAT WE ASK FOR AND WHAT WE GET. Always four channels, always eight bits,
// whatever the file contained. stb converts, and asking for one fixed shape means
// the rest of the engine never branches on what a file happened to hold. The cost
// is a byte per pixel for images that had no alpha, which is the right trade at
// this size and is worth revisiting only when an atlas is measured in hundreds of
// megabytes.
//
// COLOUR SPACE IS NOT DECIDED HERE. These bytes are whatever the file stored,
// which for a PNG is very nearly always sRGB-encoded. Lesson 3.9 established that
// an albedo must be LINEAR before it multiplies a quantity of light, and Lesson
// 4.7 hands that decode to the hardware by choosing an `_SRGB` texture format —
// the sampler then decodes for free, which is the thing Lesson 3.9's software
// path had to do by hand per texel.

#pragma once

#include <engine/core/pool.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// A forward declaration, not an include: save_ppm() only needs to NAME this
// type in its signature. Pulling framebuffer.hpp in here would paste it, and
// colour.hpp behind it, into every file that wanted to decode a PNG — the
// physical-design habit from Lesson 5.1 §3.3, applied to a two-line addition.
namespace engine { class framebuffer; }

namespace engine {

/// How a decode ended. `ok` is the only success.
///
/// An enum and not an exception, for the reason Lesson 3.5 gave and the engine
/// core still obeys: the caller writes the branch.
enum class image_status
{
    ok,
    cannot_open,    ///< the file is missing or unreadable
    bad_format,     ///< present, but stb could not make sense of it
    too_large       ///< beyond what we are willing to allocate at this point
};

[[nodiscard]] const char* name_of(image_status s);

/// Decoded pixels: `width * height` texels, four bytes each, row-major, top row
/// first.
///
/// **Top row first is the file's convention and the GPU's**, and it is why this
/// struct stores what it stores without flipping anything. Lesson 3.9's uv flip
/// happens at the *geometry* import, not here — the same rule as `load_obj`,
/// which stores what the file said. A loader that quietly reorients its data is a
/// loader whose output cannot be compared with the file it came from.
struct image_data
{
    std::vector<std::uint8_t> pixels;   ///< RGBA, 8 bits each, row-major
    int width = 0;
    int height = 0;

    /// Channels the FILE contained, before stb converted to four. Diagnostic
    /// only — the pixels above are always RGBA — but worth reporting, because
    /// "why is my alpha 255 everywhere" has this as its answer.
    int source_channels = 0;

    [[nodiscard]] std::size_t byte_count() const { return pixels.size(); }
    [[nodiscard]] bool valid() const
    {
        return width > 0 && height > 0
            && pixels.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    }
};

// ---- Lesson 5.5: an image is an asset -------------------------------------
//
// The same two aliases meshes got in Lesson 5.4, and it is worth noticing that
// adding them needed no change to `pool<T>` whatsoever — the container was written
// once, knowing nothing about geometry, and images join it by naming it.
//
// NOTE WHICH TYPE IS THE ASSET. `image_data` is what the FILE contained: RGBA8
// rows, top row first, exactly as decoded, which is what `gpu_texture::create_
// sampled` uploads. `engine::texture` (gfx/texture.hpp) is a different thing — a
// sampler-ready form you MAKE from an image — and keeping the two apart is the same
// distinction 5.5 draws everywhere: what was loaded, versus what was derived from
// what was loaded.

/// A reference to an image held in an `image_pool`.
using image_handle = handle<image_data>;

/// Storage for images the engine owns. `asset_store` has one.
using image_pool = pool<image_data>;

/// The most texels we will decode in one image, and a deliberate policy rather
/// than a technical limit.
///
/// 8192 x 8192 is 256 MB at four bytes a texel. Beyond that, something has gone
/// wrong with the asset or with the path we were handed, and failing with a name
/// beats allocating a quarter of a gigabyte and finding out later.
inline constexpr std::size_t k_max_image_texels = 8192u * 8192u;

/// Everything the decode learned, whether or not it succeeded.
///
/// **Lesson 5.3 added this, and it is a convergence rather than an invention.**
/// The engine had already grown this exact shape twice, independently:
/// `obj_report` (3.5) and `gpu_report` (4.2) are both a status enum, plus the
/// facts you actually want when something looks wrong, plus an `ok()`. Naming
/// the pattern and applying it to the third case is cheaper than arguing about
/// a fourth.
///
/// A bare `image_status` answered "did it work". These fields answer the
/// questions you ask next: how big is it, what did the FILE contain as against
/// what we handed back, and how much memory did that cost.
struct image_report
{
    image_status status = image_status::cannot_open;

    int width = 0;
    int height = 0;

    /// Channels the file contained, before stb converted to four. Diagnostic
    /// only — `image_data::pixels` is always RGBA — but it is the answer to
    /// "why is my alpha 255 everywhere".
    int source_channels = 0;

    /// Bytes of decoded pixel data: `width * height * 4`. Worth having on a
    /// report because it is the number that turns "the level takes a while to
    /// load" into "the level decodes 380 MB of textures".
    std::size_t bytes = 0;

    /// Bytes read from disk before decoding — so `bytes / file_bytes` is this
    /// asset's compression ratio, measured rather than assumed.
    std::size_t file_bytes = 0;

    [[nodiscard]] bool ok() const { return status == image_status::ok; }
};

/// Decode `path` into `out`.
///
/// @param path an absolute path, or one relative to the working directory. Use
///             `asset_path()` (Lesson 3.5) to get a file that sits beside the
///             executable, which is where the build puts them.
///
/// Returns a report rather than a bare status (Lesson 5.3). `report.ok()` is the
/// success test; `report.status` is what went wrong; the rest is what the file
/// turned out to be.
///
/// **On failure this function logs at ERROR on `log_asset` and returns.** That
/// is the engine's rule, stated once here because this is the first function to
/// follow it deliberately: *the failure is logged once, at the deepest point
/// that knows why, and callers propagate silently.* A caller that adds its own
/// error line produces two entries for one problem, and the second one has less
/// information than the first.
[[nodiscard]] image_report load_image(const char* path, image_data& out);

/// Decode a picture that is already in memory: the bytes of a PNG or a JPEG, whoever
/// read them. Lesson 6.19, for images carried inside a `.glb`. `label` is for the log.
///
/// The bytes are a FILE, not pixels: nothing here takes a width. Everything the version
/// above promises about formats and limits holds, because it is that one's second half.
[[nodiscard]] image_report load_image(std::span<const std::byte> file, const char* label,
                                      image_data& out);

/// Write a framebuffer to `path` as a binary PPM (P6). Returns false and logs on
/// failure.
///
/// Lesson 5.2 promoted this out of two demos that had each hand-rolled it. PPM
/// deserves a word of justification, because writing a PNG here would be one
/// call to `stb_image_write` and we are choosing not to:
///
/// **A test artifact should be trivially comparable, and PPM is.** The format is
/// a short ASCII header followed by raw RGB bytes — no compression, no filter
/// modes, no metadata, no timestamp. Two runs that drew the same picture produce
/// byte-identical files, so `cmp` is a valid renderer test. A PNG of the same
/// picture may differ in bytes for reasons that have nothing to do with pixels
/// (encoder version, filter heuristics), which makes the cheapest possible check
/// unavailable exactly when you need it. Every `--shot` in this repository, and
/// the golden image Lesson 5.1's refactor was verified against, is a PPM for this
/// reason.
///
/// The alpha channel is dropped: PPM has no place to put it, and a screenshot's
/// alpha is not information anybody wants.
[[nodiscard]] bool save_ppm(const framebuffer& fb, const char* path);

} // namespace engine
