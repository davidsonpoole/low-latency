#pragma once

#include <cstdint>
#include <stdexcept>
#include <vector>

inline constexpr uint32_t NIL = 0xFFFFFFFFu;

struct Order {
    uint32_t seq;
    int32_t price;
    int32_t quantity;
    uint32_t prev;
    uint32_t next;
    uint8_t isBid;

    void init(uint32_t seq, int32_t price, int32_t quantity, uint8_t isBid) {
        this->seq = seq;
        this->price = price;
        this->quantity = quantity;
        this->isBid = isBid;
    }

    void clear() {
        seq = 0;
        price = 0;
        quantity = 0;
        prev = NIL;
        next = NIL;
        isBid = 0;
    }
};

constexpr static uint32_t ORDERPOOL = 4L * 1024 * 1024;

class OrderPool {
public:
    explicit OrderPool(uint32_t cap) : slots_(cap) {
        for (uint32_t i = 0; i+1 < cap; i++) {
            slots_[i].next = i+1;
        }
        slots_[cap-1].next = NIL;
        free_ = 0;
    }

    uint32_t alloc() {
        uint32_t i = free_;
        if (i == NIL) throw std::runtime_error("order pool exhausted");
        free_ = slots_[i].next;
        slots_[i].prev= NIL;
        slots_[i].next= NIL;
        return i;
    }

    void release(uint32_t i) {
        slots_[i].next = free_;
        free_ = i;
    }

    Order&       operator[](uint32_t i)       { return slots_[i]; }
    const Order& operator[](uint32_t i) const { return slots_[i]; }

private:
    std::vector<Order> slots_;
    uint32_t free_ = NIL;
};

inline OrderPool pool(ORDERPOOL);

// Interface each book implementation satisfies. Stock is templated on the
// concrete type, so these calls devirtualize at the call site.
class OrderBook {
public:
    OrderBook() = default;
    virtual ~OrderBook() = default;
    virtual void add(uint32_t i) = 0;
    virtual void remove(uint32_t i) = 0;
    virtual bool isEmpty() = 0;
};

template <typename Book>
class Stock {
public:

    void addOrder(uint32_t i) {
        Order& o = pool[i];
        if (o.isBid) {
            bids.add(i);

        } else {
            asks.add(i);
        }

    }

    void removeOrder(uint32_t i) {
        Order& o = pool[i];
        if (o.isBid) {
            bids.remove(i);
        } else {
            asks.remove(i);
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
