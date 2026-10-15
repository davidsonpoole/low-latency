#pragma once

#include "OrderBook.h"

class UnsortedOrderBook : public OrderBook {
public:

    void add(uint32_t i) override {

        Order& o = pool[i];

        o.prev = tail;
        if (tail != NIL) {
            pool[tail].next = i;
        } else {
            head = i;
        }
        tail = i;
    }

    void remove(uint32_t i) override {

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
        } else {
            tail = prev;
        }

        o.prev = NIL;
        o.next = NIL;
    }

    bool isEmpty() override {
        return head == NIL;
    }

private:
    uint32_t head = NIL;
    uint32_t tail = NIL;

};
