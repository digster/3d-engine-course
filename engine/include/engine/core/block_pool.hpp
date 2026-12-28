// engine/include/engine/core/block_pool.hpp — many things of one kind, that come and go.
//
// Lesson 9.7. The memory of what has gone is used for what comes next: it is kept in a list, and
// the list needs no memory, because a thing that is gone has left room for a pointer. Taking one
// and giving it back are a few instructions each, whoever else is using the heap.
//
// NOT `engine::pool` (5.4), which keeps things side by side, moves them, and names them with
// handles. Here nothing ever moves, and you hold a pointer. Use that one for what the engine
// keeps, and this one for what something else must point to: a node of a list, a job.
//
// One thread at a time (9.3). A block may be given back on another thread than the one that took
// it, if a lock or the like is round both; that is what it is for in `job_system`.
#pragma once

#include <engine/core/assert.hpp>
#include <engine/core/poison.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace engine {

/// Objects of one type that come and go in any order, at addresses that do not change. See the top of this file.
template <class T>
class block_pool
{
public:
    /// Memory is asked for in slabs, the first with room for `first_slab` of them.
    explicit block_pool(std::size_t first_slab = 64)
        : first_slab_(std::max<std::size_t>(first_slab, 1)),
          next_slab_(first_slab_)
    {
    }
    ~block_pool()
    {
        ENGINE_ASSERT(living_ == 0);   // who still has one now has a pointer to nothing
        for (std::size_t i = 0, n = first_slab_; i < slabs_.size(); ++i, n *= 2) { ENGINE_PERMIT(slabs_[i].get(), n * sizeof(node)); }
    }
    block_pool(const block_pool&) = delete;
    block_pool& operator=(const block_pool&) = delete;

    template <class... Args>
    [[nodiscard]] T* create(Args&&... args)
    {
        if (free_ == nullptr) { add_slab(); }
        node* const n = free_;
        free_ = n->next;
        ++living_;
        ENGINE_PERMIT(n, sizeof(node));
        return ::new (static_cast<void*>(n->room)) T{std::forward<Args>(args)...};
    }

    void destroy(T* p)
    {
        if (p == nullptr) { return; }
        ENGINE_ASSERT(living_ > 0);
        std::destroy_at(p);
        // The thing is gone, and its room is a link of the list again.
        node* const n = ::new (static_cast<void*>(p)) node;
        n->next = free_;
        free_ = n;
        --living_;
        ENGINE_FORBID(reinterpret_cast<std::byte*>(n) + sizeof(node*), sizeof(node) - sizeof(node*));
    }

    [[nodiscard]] std::size_t living() const { return living_; }
    [[nodiscard]] std::size_t capacity() const { return capacity_; }

private:
    union node
    {
        node* next = nullptr;
        alignas(T) std::byte room[sizeof(T)];
    };

    void add_slab()
    {
        slabs_.push_back(std::make_unique<node[]>(next_slab_));
        node* const slab = slabs_.back().get();
        for (std::size_t i = next_slab_; i-- > 0;)   // backwards, so that the first is handed out first
        {
            slab[i].next = free_;
            free_ = &slab[i];
            ENGINE_FORBID(reinterpret_cast<std::byte*>(free_) + sizeof(node*), sizeof(node) - sizeof(node*));
        }
        capacity_ += next_slab_;
        next_slab_ *= 2;
    }

    std::vector<std::unique_ptr<node[]>> slabs_;
    node* free_ = nullptr;
    std::size_t first_slab_;
    std::size_t next_slab_;
    std::size_t living_ = 0;
    std::size_t capacity_ = 0;
};

} // namespace engine
