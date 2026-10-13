#pragma once

#include <cstdint>

class Order {
public:
    void init(uint64_t sequence, uint32_t price, uint32_t quantity, bool isBid) {
        _sequence = sequence;
        _price = price;
        _quantity = quantity;
        _isBid = isBid;
    }

    void clear() {
        _sequence = 0;
        _price = 0;
        _quantity = 0;
        _isBid = false;
        prev = nullptr;
        next = nullptr;
    }

    long _sequence;
    int _price;
    int _quantity;
    bool _isBid;
    Order *prev = nullptr;
    Order *next = nullptr;
};

// Interface each book implementation satisfies. Stock is templated on the
// concrete type, so these calls devirtualize at the call site.
class OrderBook {
public:
    OrderBook() = default;
    virtual ~OrderBook() = default;
    virtual void add(Order* o) = 0;
    virtual void remove(Order* o) = 0;
    virtual bool isEmpty() = 0;
};

template <typename Book>
class Stock {
public:

    void addOrder(Order *o) {
        if (o->_isBid) {
            bids.add(o);

        } else {
            asks.add(o);
        }

    }

    void removeOrder(Order *o) {

        if (o->_isBid) {
            bids.remove(o);
        } else {
            asks.remove(o);
        }
    }

    bool isEmpty() {
        return bids.isEmpty() && asks.isEmpty();
    }

private:
    uint16_t locate;
    Book bids;
    Book asks;
};
