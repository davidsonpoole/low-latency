#pragma once

#include <cstdint>

#include "book/Order.h"
#include "book/OrderPool.h"

namespace ll {

class UnsortedOrderBook {
public:
    void add(OrderPool& pool, uint32_t i) {
        Order& o = pool[i];

        o.prev = tail_;
        if (tail_ != NIL) {
            pool[tail_].next = i;
        } else {
            head_ = i;
        }
        tail_ = i;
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
        } else {
            tail_ = prev;
        }

        o.prev = NIL;
        o.next = NIL;
    }

    [[nodiscard]] bool isEmpty() const { return head_ == NIL; }

private:
    uint32_t head_ = NIL;
    uint32_t tail_ = NIL;
};

} // namespace ll
