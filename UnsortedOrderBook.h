#pragma once

#include "OrderBook.h"

class UnsortedOrderBook : public OrderBook {
public:

    void add(Order* o) override {

        // todo book in order of price
        //
        //

        o->prev = tail;
        if (tail != nullptr) {
            tail->next = o;
        } else {
            head = o;
        }
        tail = o;

        // Order *prev = nullptr;
        // Order *curr = head;
        // while (curr != nullptr) {
        //     prev = curr;
        //     curr = curr->next;
        // }
        //
        // if (prev != nullptr) {
        //     prev->next = o;
        // } else {
        //     head = o;
        // }
        // o->prev = prev;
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
        } else {
            tail = prev;
        }

        o->prev = nullptr;
        o->next = nullptr;
    }

    bool isEmpty() override {
        return head == nullptr;
    }

private:
    Order *head = nullptr;
    Order *tail = nullptr;

};
