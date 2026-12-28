// engine/src/core/arena.cpp — see the header. Lesson 9.7.
#include <engine/core/arena.hpp>

#include <engine/core/assert.hpp>
#include <engine/core/poison.hpp>

#include <algorithm>

namespace engine {

namespace {

// Every block begins at a cache line, which is a multiple of any alignment we can be asked for.
constexpr std::size_t k_block_align = 64;

} // namespace

arena::~arena() { release_blocks(0); }

void* arena::allocate(std::size_t bytes, std::size_t align)
{
    ENGINE_ASSERT(align != 0 && (align & (align - 1)) == 0 && align <= k_block_align);
    bytes = std::max<std::size_t>(bytes, 1);   // two things may not have one address
    std::size_t at = align_up(used_, align);
    if (blocks_.empty() || at + bytes > blocks_.back().size)
    {
        add_block(bytes);
        at = 0;
    }
    std::byte* const p = blocks_.back().memory + at;
    used_ = at + bytes;
    most_ = std::max(most_, used());
    ENGINE_PERMIT(p, bytes);   // these, and not the gap that aligning left before them
    return p;
}

void arena::add_block(std::size_t at_least)
{
    std::size_t size = blocks_.empty() ? first_block_ : 2 * blocks_.back().size;
    size = align_up(std::max(size, at_least), k_block_align);
    if (!blocks_.empty()) { blocks_.back().left_at = used_; }
    blocks_.push_back({static_cast<std::byte*>(::operator new(size, std::align_val_t{k_block_align})), size, 0});
    used_ = 0;
    ENGINE_FORBID(blocks_.back().memory, size);
}

void arena::release_blocks(std::size_t from)
{
    while (blocks_.size() > from)
    {
        ENGINE_PERMIT(blocks_.back().memory, blocks_.back().size);   // the system will hand it to others
        ::operator delete(blocks_.back().memory, std::align_val_t{k_block_align});
        blocks_.pop_back();
    }
}

void arena::reset()
{
    if (blocks_.size() > 1)
    {
        // It did not fit. Next time it will, and in one piece.
        const std::size_t all = capacity();
        release_blocks(0);
        first_block_ = std::max(first_block_, all);
        add_block(all);
    }
    else if (!blocks_.empty()) { ENGINE_FORBID(blocks_.back().memory, blocks_.back().size); }
    used_ = 0;
}

void arena::back_to(mark m)
{
    if (blocks_.empty()) { return; }
    ENGINE_ASSERT(m.block < blocks_.size());
    release_blocks(m.block + 1);
    ENGINE_ASSERT(m.used <= blocks_.back().size);
    used_ = m.used;
    ENGINE_FORBID(blocks_.back().memory + used_, blocks_.back().size - used_);
}

std::size_t arena::used() const
{
    std::size_t n = used_;
    for (std::size_t i = 0; i + 1 < blocks_.size(); ++i) { n += blocks_[i].left_at; }
    return n;
}

std::size_t arena::capacity() const
{
    std::size_t n = 0;
    for (const block& b : blocks_) { n += b.size; }
    return n;
}

} // namespace engine
