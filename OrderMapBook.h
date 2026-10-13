#pragma once

#include "OrderBook.h"
#include <iostream>
#include <vector>
#include <unordered_map>

class OrderMapBook : public OrderBook {
public:

    OrderMapBook() {
        orderMap.reserve(1024);
    }

    void add(Order* o) override {

        auto& level = orderMap[o->_price];

        if (level.second != nullptr && isMoreAggressive(level.second, o)) {
            level.second->next = o;
            o->prev = level.second;
            o->next = nullptr;
            level.second = o;
            return;
        }

        Order *prev = nullptr;
        Order *curr = level.first;

        while (curr != nullptr && isMoreAggressive(curr, o)) {
            prev = curr;
            curr = curr->next;
        }

        if (prev != nullptr) {
            prev->next = o;
        } else {
            level.first = o;
        }

        if (curr != nullptr) {
            curr->prev = o;
        } else {
            level.second = o;
        }

        o->prev = prev;
        o->next = curr;
    }

    void remove(Order* o) override {

        Order *prev = o->prev;
        Order *next = o->next;

        if (prev != nullptr) {
            prev->next = next;
        }
        if (next != nullptr) {
            next->prev = prev;
        }

        if (prev == nullptr || next == nullptr) {
            auto it = orderMap.find(o->_price);
            if (it != orderMap.end()) {
                if (prev == nullptr) {
                    it->second.first = next;
                }
                if (next == nullptr) {
                    it->second.second = prev;
                }
                if (it->second.first == nullptr) {
                    orderMap.erase(it);
                }
            }
        }

        o->prev = nullptr;
        o->next = nullptr;
    }

    bool isEmpty() override {

        return orderMap.size() == 0;
    }

private:
    std::unordered_map<uint32_t, std::pair<Order*, Order*>> orderMap;

    bool isMoreAggressiveLevel(Order *o1, Order *o2) {
        if (o1->_isBid) {
            return o1->_price > o2->_price;
        } else {
            return o1->_price < o2->_price;
        }
    }

    bool isMoreAggressive(Order *o1, Order *o2) {
        if (o1->_price == o2->_price) {
            return o1->_sequence < o2->_sequence;
        }
        return isMoreAggressiveLevel(o1, o2);
    }

};
