#pragma once

#include <cstdint>
#include <unordered_map>

#include "book/Order.h"
#include "book/OrderPool.h"

namespace ll {

class PriceLevelBook {
public:
    PriceLevelBook() { levels_.reserve(1024); }

    void add(OrderPool& pool, uint32_t i) {
        Order& o = pool[i];
        auto& level = levels_[o.price];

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
            auto it = levels_.find(o.price);
            if (it != levels_.end()) {
                if (prev == NIL) {
                    it->second.head = next;
                }
                if (next == NIL) {
                    it->second.tail = prev;
                }
                if (it->second.head == NIL) {
                    levels_.erase(it);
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

    std::unordered_map<int32_t, Level> levels_;
};

} // namespace ll
