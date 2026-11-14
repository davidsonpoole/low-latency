#include <cassert>
#include <cstdint>
#include <iostream>
#include <set>
#include <stdexcept>

#include "book/OrderPool.h"
#include "collections/Nil.h"

using ll::NIL;
using ll::OrderPool;

namespace {

template <typename Fn>
bool throws(Fn fn) {
    try {
        fn();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

// Every slot can be handed out exactly once, and then alloc() throws rather than
// handing out a slot that is still live.
void testExhaustionThrows() {
    constexpr uint32_t CAP = 2;
    OrderPool pool(CAP);
    const uint32_t a = pool.alloc();
    const uint32_t b = pool.alloc();
    assert(a != b && a < CAP && b < CAP);
    assert(throws([&] { pool.alloc(); }));
    assert(throws([&] { pool.alloc(); })); // stays exhausted, doesn't wrap around

    pool.release(a); // one slot back: exactly one more alloc succeeds
    assert(pool.alloc() == a);
    assert(throws([&] { pool.alloc(); }));
}

void testAllSlotsDistinct() {
    constexpr uint32_t CAP = 1000;
    OrderPool pool(CAP);
    std::set<uint32_t> seen;
    for (uint32_t n = 0; n < CAP; n++) {
        const uint32_t i = pool.alloc();
        assert(i < CAP);
        assert(seen.insert(i).second); // never the same slot twice while live
    }
    assert(throws([&] { pool.alloc(); }));
}

// The book relies on a fresh slot having NIL links (PriceLevelBook::add asserts it),
// even when the slot is recycled and its next was the free-list link.
void testAllocResetsLinks() {
    OrderPool pool(4);
    const uint32_t i = pool.alloc();
    assert(pool[i].prev == NIL && pool[i].next == NIL);

    pool[i].prev = 3;
    pool[i].next = 2;
    pool.release(i);
    const uint32_t j = pool.alloc();
    assert(j == i); // LIFO: the most recently released slot comes back first
    assert(pool[j].prev == NIL && pool[j].next == NIL);
}

void testReleaseIsLifo() {
    OrderPool pool(4);
    const uint32_t a = pool.alloc();
    const uint32_t b = pool.alloc();
    const uint32_t c = pool.alloc();
    pool.release(a);
    pool.release(c);
    pool.release(b);
    assert(pool.alloc() == b);
    assert(pool.alloc() == c);
    assert(pool.alloc() == a);
}

} // namespace

int main() {
    testExhaustionThrows();
    testAllSlotsDistinct();
    testAllocResetsLinks();
    testReleaseIsLifo();
    std::cout << "OrderPoolTest passed\n";
}
