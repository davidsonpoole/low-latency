//
// Created by Davidson Poole on 12/12/26.
//

#ifndef LOW_LATENCY_ARENA_ALLOCATOR_H
#define LOW_LATENCY_ARENA_ALLOCATOR_H
#include <cstddef>
#include <cstdlib>
#include <new>
#include <stdexcept>

class ArenaAllocator {
public:
    explicit ArenaAllocator(const std::size_t size)
        : buf_(static_cast<char*>(std::malloc(size))), size_(size) {
        if (buf_ == nullptr) {
            throw std::bad_alloc();
        }
    }

    ~ArenaAllocator() { std::free(buf_); }

    // Owns buf_, so a copy would double free it.
    ArenaAllocator(const ArenaAllocator&) = delete;
    ArenaAllocator& operator=(const ArenaAllocator&) = delete;

    // Every allocation starts on an alignof(std::max_align_t) boundary, so the
    // pointer is safe for any type. malloc already aligns buf_ itself.
    void* alloc(const std::size_t size) {
        constexpr std::size_t align = alignof(std::max_align_t);
        const std::size_t start = (offset_ + align - 1) & ~(align - 1);

        // Written as a subtraction so a huge size can't wrap around.
        if (start > size_ || size > size_ - start) {
            throw std::out_of_range("ArenaAllocator::alloc");
        }

        offset_ = start + size;
        return buf_ + start;
    }

    void free(const void*) {
        // do nothing: memory comes back all at once in reset()
    }

    void reset() noexcept { offset_ = 0; }

private:
    char* buf_;
    std::size_t size_;
    std::size_t offset_ = 0;
};

#endif // LOW_LATENCY_ARENA_ALLOCATOR_H
