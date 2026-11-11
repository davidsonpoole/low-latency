#pragma once

#include <cstdint>
#include "Order.h"

// Holds a non-owning pointer to the pool its orders live in (owned by the
// parser) and hands it to the books on each call.
template <typename Book>
class Stock {
public:
    explicit Stock(OrderPool* pool) : pool_(pool) {}

    void addOrder(uint32_t i) {
        if ((*pool_)[i].isBid) {
            bids.add(*pool_, i);
        } else {
            asks.add(*pool_, i);
        }
    }

    void removeOrder(uint32_t i) {
        if ((*pool_)[i].isBid) {
            bids.remove(*pool_, i);
        } else {
            asks.remove(*pool_, i);
        }
    }

    // Best resting order on each side, or NIL. Requires Book::front(), so only
    // usable with books that keep price-time order (e.g. SortedOrderBook).
    [[nodiscard]] uint32_t bestBid() const { return bids.front(); }
    [[nodiscard]] uint32_t bestAsk() const { return asks.front(); }

    [[nodiscard]] bool isEmpty() const {
        return bids.isEmpty() && asks.isEmpty();
    }

private:
    OrderPool* pool_;
    Book bids;
    Book asks;
};
