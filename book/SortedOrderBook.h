#pragma once

#include <cstdint>

#include "book/Order.h"
#include "book/OrderPool.h"

namespace ll {

class SortedOrderBook {
public:
    void add(OrderPool& pool, uint32_t i) {
        Order& o = pool[i];

        uint32_t prev = NIL;
        uint32_t curr = head_;
        while (curr != NIL && isMoreAggressive(pool[curr], o)) {
            prev = curr;
            curr = pool[curr].next;
        }

        if (prev != NIL) {
            pool[prev].next = i;
        } else {
            head_ = i;
        }

        if (curr != NIL) {
            pool[curr].prev = i;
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
        } else {
            head_ = next;
        }

        if (next != NIL) {
            pool[next].prev = prev;
        }

        o.prev = NIL;
        o.next = NIL;
    }

    [[nodiscard]] bool isEmpty() const { return head_ == NIL; }

    // Most aggressive resting order (best price, then earliest seq), or NIL.
    [[nodiscard]] uint32_t front() const { return head_; }

private:
    uint32_t head_ = NIL;
};

} // namespace ll
