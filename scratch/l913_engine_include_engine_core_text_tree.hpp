// engine/include/engine/core/text_tree.hpp — text that people and programs can both read.
//
// Lesson 9.8. A line is a name and some values. Braces hold the lines that belong to it:
//
//     // The lamp over the door.
//     entity lamp {
//         transform {
//             position 1.5 0.6 1.2
//         }
//         model "old lantern.glb"
//     }
//
// That is the whole language. It has no numbers, no lists and no types: everything is a word,
// and whoever reads it knows what word to expect. One line for each fact, because that is what
// version control shows, merges and blames. (Two on a line, with a ';' between them, can be read
// as well. We never write that.)
//
// The parser builds a tree in an arena (9.7) and knows nothing about scenes. It will not recurse
// and will not crash, whatever the file says; its tests throw damaged files at it.
#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine {

class arena;

/// One line, and what stands in its braces.
struct text_node
{
    std::string_view name;
    std::span<const std::string_view> values;
    const text_node* first = nullptr;   ///< the first line inside
    const text_node* next = nullptr;    ///< the next one beside it
    int line = 0;                       ///< where it stands in the file, from 1

    /// The first line inside with that name, or null.
    [[nodiscard]] const text_node* find(std::string_view child) const;
};

/// A text that has been read: its outermost lines, or what was wrong with it. The nodes lie in the arena that
/// `parse_text` was given, and point into the text itself.
struct text_tree
{
    const text_node* first = nullptr;
    int error_line = 0;
    std::string error;   ///< empty if the text could be read

    [[nodiscard]] bool ok() const { return error.empty(); }
};

/// Braces inside braces, at most. Whoever walks the tree may recurse, because of this number.
inline constexpr int k_text_depth = 100;

/// Read `text`. Everything in the tree, the words too, lives in `memory`, and `text` may go.
[[nodiscard]] text_tree parse_text(std::string_view text, arena& memory);

/// A number, all of the word and nothing else. No infinity, no "nan", and a point is a point
/// whatever country the computer is set to.
[[nodiscard]] bool read_number(std::string_view word, double& out);

/// Writes what `parse_text` reads, always the same way: four spaces, one fact a line.
class text_writer
{
public:
    /// Begin a line.
    text_writer& node(std::string_view name);

    /// Add a value to it, in quotes if it needs them.
    text_writer& word(std::string_view w);

    /// Add the shortest number that is read back as exactly `v`. With a `unit` the file has
    /// `v / unit`: give pi/180 and an angle in radians is written in degrees. `v` must be finite.
    text_writer& number(float v, double unit = 1.0);

    /// The lines from here to `close` belong to this one. If there are none, no braces.
    void open();
    void close();

    /// An empty line before the next.
    void gap() { gap_ = !text_.empty(); }

    /// The text, and the writer is empty again.
    [[nodiscard]] std::string take();

private:
    std::string text_;
    int depth_ = 0;
    bool opened_ = false;   ///< `open` was called, and nothing has been put inside yet
    bool gap_ = false;
};

/// Write a node as it was read, with everything in it. Comments are not in the tree.
void write_node(text_writer& to, const text_node& n);

} // namespace engine
