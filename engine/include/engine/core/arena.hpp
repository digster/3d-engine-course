// engine/include/engine/core/arena.hpp — memory that is given back all at once.
//
// Lesson 9.7. A block of memory and a number: how much of it is taken. Asking for some is adding
// to the number. Giving back is setting it to zero, for everything at once, however many things
// that were. It is the right allocator for what is needed UNTIL something ends: a frame, a file
// being read, a function.
//
//     engine::arena scratch;
//     std::span<float> depth = scratch.make_array<float>(items.size());
//     engine::arena_vector<int> order(scratch);     // a std::vector that takes its memory here
//     ...
//     scratch.reset();                              // and all of it is gone
//
// WHAT IT ASKS OF YOU. Nothing in it is destroyed: no destructor runs. `make` and `make_array`
// refuse types that need one. And a pointer into an arena is good until the reset and not a
// moment longer. AddressSanitizer knows about arenas here, and stops a program that forgets.
//
// One thread at a time (9.3). Give each thread its own, or do not share.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine {

/// The next multiple of `align`, which must be a power of two. Lesson 9.7 §4.
[[nodiscard]] constexpr std::size_t align_up(std::size_t n, std::size_t align) { return (n + align - 1) & ~(align - 1); }

/// Memory for things that all end at the same time: a frame, a level that is being read. Taking some is an
/// addition, giving back is `reset`, and nothing is given back alone. See the top of this file.
class arena
{
public:
    /// The first block is taken when something is first asked for, with room for `first_block`.
    explicit arena(std::size_t first_block = std::size_t{64} * 1024)
        : first_block_(first_block)
    {
    }
    ~arena();
    arena(const arena&) = delete;
    arena& operator=(const arena&) = delete;

    /// Memory for `bytes`, at an address that is a multiple of `align`. Never null: if this block
    /// is full there will be another, twice as large.
    [[nodiscard]] void* allocate(std::size_t bytes, std::size_t align = alignof(std::max_align_t));

    /// `n` of them, all zero, or as their constructor leaves them.
    template <class T>
        requires std::is_trivially_destructible_v<T>
    [[nodiscard]] std::span<T> make_array(std::size_t n)
    {
        T* const p = static_cast<T*>(allocate(n * sizeof(T), alignof(T)));
        std::uninitialized_value_construct_n(p, n);
        return {p, n};
    }

    template <class T, class... Args>
        requires std::is_trivially_destructible_v<T>
    [[nodiscard]] T* make(Args&&... args)
    {
        return ::new (allocate(sizeof(T), alignof(T))) T{std::forward<Args>(args)...};
    }

    /// Everything is given back. The memory stays, in ONE block with room for all that was asked
    /// for this time; so if the next frame is like the last, nothing asks the system any more.
    void reset();

    /// A place to go back to. See `arena_scope`.
    struct mark
    {
        std::size_t block = 0;
        std::size_t used = 0;
    };
    [[nodiscard]] mark here() const { return {blocks_.empty() ? 0 : blocks_.size() - 1, used_}; }
    void back_to(mark m);

    /// Bytes taken now; the most that were taken at any moment; and what we hold altogether.
    [[nodiscard]] std::size_t used() const;
    [[nodiscard]] std::size_t most_used() const { return most_; }
    [[nodiscard]] std::size_t capacity() const;
    [[nodiscard]] std::size_t block_count() const { return blocks_.size(); }

private:
    struct block
    {
        std::byte* memory = nullptr;
        std::size_t size = 0;
        std::size_t left_at = 0;   ///< how much was taken when the next block was begun
    };
    void add_block(std::size_t at_least);
    void release_blocks(std::size_t from);

    std::vector<block> blocks_;
    std::size_t used_ = 0;   ///< of the last block
    std::size_t most_ = 0;
    std::size_t first_block_;
};

/// What is taken from the arena while this lives is given back when it dies. For a function that
/// needs scratch memory and is called by one that does as well.
class arena_scope
{
public:
    explicit arena_scope(arena& a)
        : arena_(a),
          mark_(a.here())
    {
    }
    ~arena_scope() { arena_.back_to(mark_); }
    arena_scope(const arena_scope&) = delete;
    arena_scope& operator=(const arena_scope&) = delete;

private:
    arena& arena_;
    arena::mark mark_;
};

/// For the standard library's containers. Giving back does nothing: the arena does that. So a
/// vector that grows leaves its smaller selves behind; reserve if you know how many.
template <class T>
class arena_allocator
{
public:
    using value_type = T;

    arena_allocator(arena& a)   // not explicit, so that `arena_vector<int> v(scratch)` reads well
        : arena_(&a)
    {
    }
    template <class U>
    arena_allocator(const arena_allocator<U>& other)
        : arena_(other.source())
    {
    }

    [[nodiscard]] T* allocate(std::size_t n) { return static_cast<T*>(arena_->allocate(n * sizeof(T), alignof(T))); }
    void deallocate(T*, std::size_t) {}

    [[nodiscard]] arena* source() const { return arena_; }
    template <class U>
    [[nodiscard]] bool operator==(const arena_allocator<U>& other) const
    {
        return arena_ == other.source();
    }

private:
    arena* arena_;
};

/// A `std::vector` that takes its memory from an arena. Reserve first: what it grows out of stays behind until `reset`.
template <class T>
using arena_vector = std::vector<T, arena_allocator<T>>;

} // namespace engine
