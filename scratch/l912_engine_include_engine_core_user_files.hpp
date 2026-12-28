// engine/include/engine/core/user_files.hpp — where a program may write.
//
// Lesson 9.12. What lies beside a program belongs to whoever installed it, and often nobody else may
// change it. What a program writes goes to a place of its own that every system has for that:
//
//     Linux      ~/.local/share/World/
//     Windows    C:\Users\somebody\AppData\Roaming\World\      (UTF-8 here; SDL translates)
//     macOS      ~/Library/Application Support/World/
//
// The directory has the name that `app_config::name` gives, so call these after `platform::start`.
#pragma once

#include <string>
#include <string_view>

namespace engine {

/// With a separator at the end, and there when this returns. Empty if there is none: a program may
/// run for somebody who has no home.
[[nodiscard]] std::string user_directory();

/// A file in it, or empty.
[[nodiscard]] std::string user_file(std::string_view name);

} // namespace engine
