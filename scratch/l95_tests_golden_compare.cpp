// tests/golden/compare.cpp — is this still the picture it was?
//
//     golden_compare shot.ppm golden.ppm            exit 0 if near enough
//     golden_compare shot.ppm golden.ppm --write    bless: make the shot the new golden
//     golden_compare shot.ppm golden.ppm --allow 3  as near as this, for a graphics card (9.5)
//
// Lesson 9.2. A golden image is a picture somebody once looked at and said yes to. What it
// REMEMBERS is a choice. Remember every byte, or a hash of them, and the test fails on the
// next processor, whose multiply rounds one step differently; for nineteen lessons this
// course had one of those, and it could pass on exactly one computer. Remember too little
// and it passes whatever you do.
//
// This one remembers 64 x 36 averages. A few pixels out by one step move an average by
// nothing you can store, and every one of the bugs in tests/mutate.py that changes a picture
// at all moves some average by more than a whole step (9.2 §6 has the table). The golden is
// itself a small picture, seven kilobytes, so `git diff` in a browser shows what changed.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

constexpr int k_across = 64;
constexpr int k_down = 36;

/// How far an average may move, in steps of an 8-bit colour. The golden is rounded to whole
/// steps, so half of one is lost before anything is compared; the rest is for the arithmetic
/// of other machines.
constexpr double k_allowed = 0.75;

struct image
{
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgb;
};

/// A binary PPM as `save_ppm` writes them: "P6", two sizes, 255, one space, bytes.
bool read(const char* path, image& out)
{
    std::ifstream in(path, std::ios::binary);
    std::string magic;
    int most = 0;
    in >> magic >> out.width >> out.height >> most;
    if (!in || magic != "P6" || most != 255 || out.width <= 0 || out.height <= 0) { return false; }
    in.get();
    out.rgb.assign(std::istreambuf_iterator<char>(in), {});
    return out.rgb.size() == static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 3;
}

using block = std::array<double, 3>;

std::vector<block> averages(const image& im)
{
    std::vector<block> sum(k_across * k_down, block{});
    std::vector<int> count(k_across * k_down, 0);
    for (int y = 0; y < im.height; ++y)
    {
        for (int x = 0; x < im.width; ++x)
        {
            const auto at = static_cast<std::size_t>((y * k_down / im.height) * k_across + x * k_across / im.width);
            const std::uint8_t* p = &im.rgb[static_cast<std::size_t>(y * im.width + x) * 3];
            for (std::size_t c = 0; c < 3; ++c) { sum[at][c] += p[c]; }
            ++count[at];
        }
    }
    for (std::size_t i = 0; i < sum.size(); ++i)
    {
        for (double& v : sum[i]) { v /= std::max(count[i], 1); }
    }
    return sum;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::puts("usage: golden_compare shot.ppm golden.ppm [--write | --allow STEPS]");
        return 2;
    }
    image shot;
    if (!read(argv[1], shot) || shot.width < k_across || shot.height < k_down)
    {
        std::printf("%s is not a picture this program can read\n", argv[1]);
        return 2;
    }
    const std::vector<block> now = averages(shot);

    if (argc > 3 && std::strcmp(argv[3], "--write") == 0)
    {
        std::ofstream out(argv[2], std::ios::binary);
        out << "P6\n"
            << k_across << ' ' << k_down << "\n255\n";
        for (const block& b : now)
        {
            for (const double v : b) { out.put(static_cast<char>(static_cast<std::uint8_t>(std::lround(v)))); }
        }
        std::printf("wrote %s\n", argv[2]);
        return out.good() ? 0 : 2;
    }

    const double allowed = argc > 4 && std::strcmp(argv[3], "--allow") == 0 ? std::atof(argv[4]) : k_allowed;
    image golden;
    if (!read(argv[2], golden) || golden.width != k_across || golden.height != k_down)
    {
        std::printf("there is no golden at %s: look at the picture, and if it is right, bless it\n", argv[2]);
        return 2;
    }
    double worst = 0.0;
    std::size_t where = 0;
    int out_of_line = 0;
    for (std::size_t i = 0; i < now.size(); ++i)
    {
        double off = 0.0;
        for (std::size_t c = 0; c < 3; ++c) { off = std::max(off, std::fabs(now[i][c] - static_cast<double>(golden.rgb[i * 3 + c]))); }
        out_of_line += off > allowed ? 1 : 0;
        if (off > worst)
        {
            worst = off;
            where = i;
        }
    }
    const int bx = static_cast<int>(where) % k_across;
    const int by = static_cast<int>(where) / k_across;
    std::printf("furthest average: %.3f of a step (%.2f allowed), %d of %d blocks over, worst around pixel (%d, %d)\n", worst, allowed,
                out_of_line, k_across * k_down, (2 * bx + 1) * shot.width / (2 * k_across), (2 * by + 1) * shot.height / (2 * k_down));
    if (out_of_line == 0) { return 0; }
    std::printf("    it was (%d %d %d) and is (%.1f %.1f %.1f)\n    %s is the picture as it is now\n", golden.rgb[where * 3],
                golden.rgb[where * 3 + 1], golden.rgb[where * 3 + 2], now[where][0], now[where][1], now[where][2], argv[1]);
    return 1;
}
