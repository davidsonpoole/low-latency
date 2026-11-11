#pragma once

#include "Order.h"

class SortedOrderBook {
public:

    void add(OrderPool& pool, uint32_t i) {

        Order& o = pool[i];

        uint32_t prev = NIL;
        uint32_t curr = head;
        while (curr != NIL && isMoreAggressive(pool[curr], o)) {
            prev = curr;
            curr = pool[curr].next;
        }

        if (prev != NIL) {
            pool[prev].next = i;
        } else {
            head = i;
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
            head = next;
        }

        if (next != NIL) {
            pool[next].prev = prev;
        } 

        o.prev = NIL;
        o.next = NIL;
    }

    [[nodiscard]] bool isEmpty() const {
        return head == NIL;
    }

    // Most aggressive resting order (best price, then earliest seq), or NIL.
    [[nodiscard]] uint32_t front() const {
        return head;
    }

private:
    uint32_t head = NIL;

    bool isMoreAggressiveLevel(Order& o1, Order& o2) {
        if (o1.isBid) {
            return o1.price > o2.price;
        } else {
            return o1.price < o2.price;
        }
    }

    bool isMoreAggressive(Order& o1, Order& o2) {
        if (o1.price == o2.price) {
            return o1.seq< o2.seq;
        }
        return isMoreAggressiveLevel(o1, o2);
    }

};
