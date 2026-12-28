// engine/include/engine/core/thread_owner.hpp — "this belongs to one thread", said so that a
// machine can check it.
//
// Lesson 9.3. Most of an engine needs no locks, because most of it is used from one thread.
// That is a rule, and a rule nobody checks is broken the day somebody moves a call into a
// callback. Give such an object a `thread_owner` and start its functions with
//
//     ENGINE_ASSERT(owner_.here());
//
// It costs one comparison in a debug build and nothing in others.
#pragma once

#include <SDL3/SDL_thread.h>

namespace engine {

/// Something that belongs to one thread, and can say whether this is the one.
class thread_owner
{
public:
    /// Owned by whoever constructs it.
    thread_owner()
        : id_(SDL_GetCurrentThreadID())
    {}

    /// Is this the thread it belongs to?
    [[nodiscard]] bool here() const { return SDL_GetCurrentThreadID() == id_; }

    /// Hand it over: from now on it belongs to the thread that calls this. The old owner must
    /// have finished with it, and something must have told you so: a join, a queue, a lock.
    void take() { id_ = SDL_GetCurrentThreadID(); }

private:
    SDL_ThreadID id_;
};

} // namespace engine
