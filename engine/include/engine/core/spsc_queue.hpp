// engine/include/engine/core/spsc_queue.hpp — one thread puts in, one thread takes out.
//
// Lesson 9.3. The smallest useful thing two threads can share without a lock, and the
// mixer's whole conversation with the audio thread goes through one.
//
// WHY IT WORKS. Each index is written by one thread only: `tail_` by the producer, `head_` by
// the consumer. So nothing is ever written twice at once. What is left is ORDER. The consumer
// must not see the new tail before it can see the item the tail promises, and the producer
// must not see the new head before the consumer has finished reading the slot it gives back.
// That is one release store and one acquire load in each direction, and it is all there is.
//
// ONE PRODUCER AND ONE CONSUMER, and nothing checks it but you (and ThreadSanitizer, in a
// test). Two producers would both write the same slot. Two consumers would both take it.
#pragma once

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <type_traits>
#include <vector>

namespace engine {

/// What two threads write should be this far apart, or they pass one cache line back and
/// forth and wait for it (Lesson 9.3 §7: twenty times slower). 64 on x86-64 and most ARM;
/// Apple's is 128. (`std::hardware_destructive_interference_size` is the standard's name for
/// it, and GCC warns whoever uses it in a header, because it varies with -mtune.)
inline constexpr std::size_t k_cache_line = 128;

#ifdef _MSC_VER
    #pragma warning(push)
    #pragma warning(disable : 4324)   // "structure was padded due to alignment specifier": yes, that is what it is for
#endif

/// A bounded queue from one thread to one other. Never allocates after construction, never
/// waits: `push` and `pop` say no instead.
template <typename T>
class spsc_queue
{
    static_assert(std::is_trivially_copyable_v<T>, "items are copied in and out as bytes");

public:
    /// Room for `at_least` items; rounded up to a power of two, so that wrapping is a mask.
    explicit spsc_queue(std::size_t at_least)
        : ring_(std::bit_ceil(std::max<std::size_t>(at_least, 2))),
          mask_(ring_.size() - 1)
    {}

    spsc_queue(const spsc_queue&) = delete;
    spsc_queue& operator=(const spsc_queue&) = delete;

    [[nodiscard]] std::size_t capacity() const { return ring_.size(); }

    /// PRODUCER ONLY. False if it is full.
    [[nodiscard]] bool push(const T& item)
    {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);   // ours: nobody else writes it
        if (tail - head_seen_ == ring_.size())
        {
            head_seen_ = head_.load(std::memory_order_acquire);
            if (tail - head_seen_ == ring_.size()) { return false; }
        }
        ring_[tail & mask_] = item;
        tail_.store(tail + 1, std::memory_order_release);   // the item first, then the news of it
        return true;
    }

    /// PRODUCER ONLY. How many pushes are sure to succeed. More may.
    [[nodiscard]] std::size_t room()
    {
        head_seen_ = head_.load(std::memory_order_acquire);
        return ring_.size() - (tail_.load(std::memory_order_relaxed) - head_seen_);
    }

    /// CONSUMER ONLY. False if it is empty.
    [[nodiscard]] bool pop(T& out)
    {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        if (head == tail_seen_)
        {
            tail_seen_ = tail_.load(std::memory_order_acquire);
            if (head == tail_seen_) { return false; }
        }
        out = ring_[head & mask_];
        head_.store(head + 1, std::memory_order_release);   // we are done reading it: the slot is yours
        return true;
    }

private:
    // The indices only ever go up, and are masked where they are used. `tail - head` is then
    // the number of items even after they wrap, and full and empty look different.
    std::vector<T> ring_;
    std::size_t mask_;

    // Each side's own, on a line of its own. `*_seen_` is the last value read of the other
    // side's index: while it already says there is room, there is no need to ask again.
    alignas(k_cache_line) std::atomic<std::size_t> tail_{0};
    std::size_t head_seen_ = 0;
    alignas(k_cache_line) std::atomic<std::size_t> head_{0};
    std::size_t tail_seen_ = 0;
};

#ifdef _MSC_VER
    #pragma warning(pop)
#endif

} // namespace engine
