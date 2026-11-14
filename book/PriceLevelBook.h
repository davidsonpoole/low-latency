#pragma once

#include <cstdint>

#include "book/Order.h"
#include "book/OrderPool.h"
#include "collections/DirectMap.h"

namespace ll {

class PriceLevelBook {
public:
    PriceLevelBook() : levels_(32) {}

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
            auto level = levels_.find(o.price);
            if (level != nullptr) {
                if (prev == NIL) {
                    level->head = next;
                }
                if (next == NIL) {
                    level->tail = prev;
                }
                if (level->head == NIL) {
                    levels_.erase(o.price);
                }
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
