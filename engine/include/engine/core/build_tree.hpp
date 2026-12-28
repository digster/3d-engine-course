// engine/include/engine/core/build_tree.hpp — where this program was built, if it still stands there.
//
// Lesson 9.9. A program finds its data beside itself (3.5), and that is a copy. Whoever works on
// the originals wants the program to read those. So the build leaves a note beside its programs,
// `build_tree.txt`, that says where everything came from. A program that is packed and sent to
// somebody has no such note (9.12) and knows only what lies beside it.
#pragma once

#include <string>

namespace engine {

/// What the note beside a program says. Everything is empty if there is none.
struct build_tree
{
    std::string source;    ///< the directory with assets/ and shaders/; empty: there is no note
    std::string build;     ///< what `cmake --build` is given
    std::string cmake;     ///< the program itself
    std::string config;    ///< RelWithDebInfo and so on
    std::string shaders;   ///< the target that compiles the shaders and copies them here
    std::string shaders_done;   ///< a file that is touched when it has finished with all of them

    [[nodiscard]] bool found() const { return !source.empty(); }
};

/// Read once, when first asked for.
[[nodiscard]] const build_tree& this_build();

} // namespace engine
