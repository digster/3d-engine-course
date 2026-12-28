// engine/include/engine/core/save_file.hpp — replace a file, or leave it alone.
//
// Lesson 9.8.
#pragma once

#include <string_view>

namespace engine {

/// Put `bytes` into the file `path`. If there was one, it is replaced in one step when the new one
/// is complete and on the disk: a full disk, a crash or a power cut costs you the new version and
/// never both. False, and a line in the log, if it did not work; then nothing has changed.
bool save_file(const char* path, std::string_view bytes);

} // namespace engine
