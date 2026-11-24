#pragma once

#include <algorithm>
#include <cassert>
#include <cstdint>

#include "book/Order.h"
#include "book/OrderPool.h"
#include "collections/DirectMap.h"

namespace ll {

inline long peakLiveLevels = 0;
inline long liveLevels = 0;

class PriceLevelBook {
public:
    PriceLevelBook() : levels_(512) {}

    void add(OrderPool& pool, uint32_t i) {
        Order& o = pool[i];
        Level& level = levels_.findOrInsert(o.price);

        if (level.tail != NIL && isMoreAggressive(pool[level.tail], o)) {
            pool[level.tail].next = i;
            o.prev = level.tail;
            o.next = NIL;
            level.tail = i;
            return;
        }

        // consider adding a constexpr boolean to include stats
        if (level.head == NIL) {
            liveLevels++;
            peakLiveLevels = std::max(peakLiveLevels, liveLevels);
        }

        uint32_t prev = NIL;
        uint32_t curr = level.head;

        while (curr != NIL && isMoreAggressive(pool[curr], o)) {
            prev = curr;
            curr = pool[curr].next;
        }

        if (prev != NIL) {
            pool[prev].next = i;
        } else {
            level.head = i;
        }

        if (curr != NIL) {
            pool[curr].prev = i;
        } else {
            level.tail = i;
        }

        o.prev = prev;
        o.next = curr;
    }

    void remove(OrderPool& pool, uint32_t i) {
        Order& o = pool[i];

        uint32_t prev = o.prev;
        uint32_t next = o.next;

        if (prev != NIL) {
            pool[prev].next = next;
        }
        if (next != NIL) {
            pool[next].prev = prev;
        }

        if (prev == NIL || next == NIL) {
            const std::size_t slot = levels_.slotOf(o.price);
            assert(slot != decltype(levels_)::npos);
            Level& level = levels_.valueAt(slot);
            if (prev == NIL) {
                level.head = next;
            }
            if (next == NIL) {
                level.tail = prev;
            }
            if (level.head == NIL) {
                levels_.eraseAt(slot);
                liveLevels--;
            }
        }

        o.prev = NIL;
        o.next = NIL;
    }

    [[nodiscard]] bool isEmpty() const { return levels_.empty(); }

private:
    struct Level {
        uint32_t head = NIL;
        uint32_t tail = NIL;
    };

    DirectMap<int32_t, Level, 2> levels_;
};

} // namespace ll
