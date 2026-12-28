// engine/include/engine/core/poison.hpp — memory that nobody may touch at the moment.
//
// Lesson 9.7. AddressSanitizer watches what `new` gives out, and to it a whole arena is one thing
// that is in use. With these two an allocator of ours tells it which bytes of that are spoken for,
// so that a pointer kept too long stops the program as surely as it would with `delete`.
// Without the sanitizer they are nothing at all.
#pragma once

#if defined(__SANITIZE_ADDRESS__)
#define ENGINE_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define ENGINE_ASAN 1
#endif
#endif

#ifdef ENGINE_ASAN
#include <sanitizer/asan_interface.h>
#define ENGINE_FORBID(p, n) ASAN_POISON_MEMORY_REGION(p, n)
#define ENGINE_PERMIT(p, n) ASAN_UNPOISON_MEMORY_REGION(p, n)
#else
#define ENGINE_FORBID(p, n) (static_cast<void>(p), static_cast<void>(n))
#define ENGINE_PERMIT(p, n) (static_cast<void>(p), static_cast<void>(n))
#endif
