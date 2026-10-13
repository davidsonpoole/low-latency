#pragma once

#include "OrderBook.h"

class SortedOrderBook : public OrderBook {
public:

    void add(Order* o) override {

        Order *prev = nullptr;
        Order *curr = head;
        while (curr != nullptr && isMoreAggressive(curr, o)) {
            prev = curr;
            curr = curr->next;
        }

        if (prev != nullptr) {
            prev->next = o;
        } else {
            head = o;
        }

        if (curr != nullptr) {
            curr->prev = o;
        }

        o->prev = prev;
        o->next = curr;
    }

    void remove(Order* o) override {

        Order *prev = o->prev;
        Order *next = o->next;
        if (prev != nullptr) {
            prev->next = next;
        } else {
            head = next;
        }

        if (next != nullptr) {
            next->prev = prev;
        } 

        o->prev = nullptr;
        o->next = nullptr;
    }

    bool isEmpty() override {
        return head == nullptr;
    }

private:
    Order *head = nullptr;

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
