#pragma once

#include "OrderBook.h"
#include <cstdint>
#include <iostream>
#include <vector>
#include <unordered_map>

class OrderMapBook : public OrderBook {
public:

    OrderMapBook() {
        orderMap.reserve(1024);
    }

    void add(uint32_t i) override {

        Order& o = pool[i];
        auto& level = orderMap[o.price];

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

    void remove(uint32_t i) override {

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
            auto it = orderMap.find(o.price);
            if (it != orderMap.end()) {
                if (prev == NIL) {
                    it->second.head = next;
                }
                if (next == NIL) {
                    it->second.tail = prev;
                }
                if (it->second.head == NIL) {
                    orderMap.erase(it);
                }
            }
        }

        o.prev = NIL;
        o.next = NIL;
    }

    bool isEmpty() override {

        return orderMap.size() == 0;
    }

private:
    struct Level { uint32_t head = NIL; uint32_t tail = NIL; };
    std::unordered_map<uint32_t, Level> orderMap;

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
