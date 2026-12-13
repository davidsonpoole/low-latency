//
// Created by davidson on 11/12/26.
//

#ifndef LOW_LATENCY_HUGEPAGEALLOCATOR_H
#define LOW_LATENCY_HUGEPAGEALLOCATOR_H
#include <cstddef>
#include <sys/mman.h>
#include <iostream>
#include <new>

namespace ll {

template <typename T>
struct HugePageAllocator {
    using value_type = T;
    static constexpr std::size_t HUGE_PAGE = 2 * 1024 * 1024;

    HugePageAllocator() = default;
    template <typename U>
    HugePageAllocator(const HugePageAllocator<U>&) noexcept {}

    [[nodiscard]] T* allocate(std::size_t n) {
        const std::size_t bytes = roundUp(n * sizeof(T));
        void* p = MAP_FAILED;
#ifdef MAP_HUGETLB // Linux only; macOS has no MAP_HUGETLB, so it goes straight to normal pages
        p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB | POPULATE, -1, 0);
        if (p == MAP_FAILED) {
            std::cerr << "warning: no reserved huge pages for " << (bytes >> 20)
                        << " MB, using normal pages\n";
        }
#endif
        if (p == MAP_FAILED) {
            p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | POPULATE, -1, 0);
            if (p == MAP_FAILED) {
                throw std::bad_alloc();
            }
        }
        return static_cast<T*>(p);
    }

    void deallocate(T* p, std::size_t n) noexcept {
        munmap(p, roundUp(n * sizeof(T)));
    }

    friend bool operator==(const HugePageAllocator&, const HugePageAllocator&) {
        return true; // stateless: any instance can free memory from any other
    }

private:
    // MAP_POPULATE (prefault every page up front) is Linux only too.
#ifdef MAP_POPULATE
    static constexpr int POPULATE = MAP_POPULATE;
#else
    static constexpr int POPULATE = 0;
#endif

    static std::size_t roundUp(std::size_t bytes) {
        return (bytes + HUGE_PAGE - 1) & ~(HUGE_PAGE - 1);
    }
};
}

#endif // LOW_LATENCY_HUGEPAGEALLOCATOR_H
