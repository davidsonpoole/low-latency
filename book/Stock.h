#pragma once

#include <cstdint>

#include "book/Order.h"
#include "book/OrderBook.h"
#include "book/OrderPool.h"

namespace ll {

// Both sides of one instrument. Holds a non-owning reference to the pool its
// orders live in, and hands it to the books on each call.
template <OrderBook Book>
class Stock {
public:
    explicit Stock(OrderPool& pool) : pool_(pool) {}

    void addOrder(uint32_t i) { sideOf(i).add(pool_, i); }
    void removeOrder(uint32_t i) { sideOf(i).remove(pool_, i); }

    // Best resting order on each side, or NIL.
    [[nodiscard]] uint32_t bestBid() const requires PriceTimeBook<Book> { return bids_.front(); }
    [[nodiscard]] uint32_t bestAsk() const requires PriceTimeBook<Book> { return asks_.front(); }

    [[nodiscard]] bool isEmpty() const { return bids_.isEmpty() && asks_.isEmpty(); }

private:
    Book& sideOf(uint32_t i) { return pool_[i].side == Side::Bid ? bids_ : asks_; }

    OrderPool& pool_;
    Book bids_;
    Book asks_;
};

} // namespace ll
