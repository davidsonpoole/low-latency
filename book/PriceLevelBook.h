#pragma once

#include <cstdint>
#include <cassert>

#include "book/Order.h"
#include "book/OrderPool.h"
#include "collections/DirectMap.h"

namespace ll {

inline long peakLiveLevels;
inline long liveLevels;

// Each price level is a circular doubly linked list threaded through a sentinel slot
// in the pool. The sentinel's next is the head and its prev is the tail, and an empty
// list is a sentinel pointing at itself. No link is ever NIL, so linking and unlinking
// have no special cases.
class PriceLevelBook {
public:
    PriceLevelBook() : levels_(32) {}

    void add(OrderPool& pool, uint32_t i) {
        Order& o = pool[i];
        assert(o.prev == NIL && o.next == NIL); // assert order isn't already booked
        Level& level = levels_.findOrInsert(o.price);
        if (level.sentinel == NIL) {
            liveLevels++;
            peakLiveLevels = std::max(peakLiveLevels, liveLevels);
            level.sentinel = makeSentinel(pool);
        }
        const uint32_t s = level.sentinel;

        // Walk back from the tail. Refs only increase, so a new order is almost always
        // the least aggressive and this loop runs zero times.
        uint32_t prev = pool[s].prev;
        while (prev != s && !isMoreAggressive(pool[prev], o)) {
            prev = pool[prev].prev;
        }
        const uint32_t next = pool[prev].next;
        o.prev = prev;
        o.next = next;
        pool[prev].next = i;
        pool[next].prev = i;
    }

    void remove(OrderPool& pool, uint32_t i) {
        Order& o = pool[i];
        assert(o.prev != NIL && o.next != NIL); // removing an order that isn't in the book

        const uint32_t prev = o.prev;
        const uint32_t next = o.next;

        pool[prev].next = next;
        pool[next].prev = prev;

        if (prev == next) {
            // level is empty
            levels_.erase(o.price);
            pool.release(prev);
            liveLevels--;
        }

        o.prev = NIL;
        o.next = NIL;
    }

    [[nodiscard]] bool isEmpty() const { return levels_.empty(); }

private:
    struct Level {
        uint32_t sentinel = NIL; // NIL only for a level findOrInsert just created
    };

    static uint32_t makeSentinel(OrderPool& pool) {
        const uint32_t s = pool.alloc();
        pool[s].prev = s;
        pool[s].next = s;
        return s;
    }

    DirectMap<int32_t, Level, 2> levels_;
};

} // namespace ll
