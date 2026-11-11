#pragma once

#include "Order.h"
#include <cstdint>
#include <unordered_map>

class PriceLevelBook {
public:

    PriceLevelBook() {
        orderMap.reserve(1024);
    }

    void add(OrderPool& pool, uint32_t i) {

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

    [[nodiscard]] bool isEmpty() const {

        return orderMap.empty();
    }

private:
    struct Level { uint32_t head = NIL; uint32_t tail = NIL; };
    std::unordered_map<uint32_t, Level> orderMap;

    static bool isMoreAggressiveLevel(const Order& o1, const Order& o2) {
        if (o1.isBid) {
            return o1.price > o2.price;
        }
        return o1.price < o2.price;
    }

    static bool isMoreAggressive(const Order& o1, const Order& o2) {
        if (o1.price == o2.price) {
            return o1.seq< o2.seq;
        }
        return isMoreAggressiveLevel(o1, o2);
    }

};
