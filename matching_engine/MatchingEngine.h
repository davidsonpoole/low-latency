#pragma once

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "book/Order.h"
#include "book/OrderBook.h"
#include "book/OrderPool.h"
#include "book/SortedOrderBook.h"
#include "book/Stock.h"
#include "collections/DirectMap.h"

namespace ll {

// Single-instrument price-time matching engine built on the shared book code.
template <PriceTimeBook Book = SortedOrderBook>
class MatchingEngine {
public:
    // capacity: max resting orders; must be a power of two (DirectMap mask).
    explicit MatchingEngine(uint32_t capacity)
        : pool_(capacity), stock_(pool_), orders_(capacity) {}

    // Stock refers to pool_, so the engine must stay put.
    MatchingEngine(const MatchingEngine&) = delete;
    MatchingEngine& operator=(const MatchingEngine&) = delete;

    // onFill(price, quantity, removerSeq, adderSeq) is called per fill.
    // seq must be nonzero (DirectMap's empty marker) and increasing (time priority).
    template <typename F>
    void order(uint32_t seq, int32_t price, int32_t quantity, Side side, F onFill) {
        assert(seq != 0);
        uint32_t i = pool_.alloc();
        pool_[i].init(seq, price, quantity, side);

        match(i, onFill);

        if (pool_[i].quantity > 0) {
            stock_.addOrder(i);
            orders_.insert(seq, i);
        } else {
            pool_.release(i);
        }
    }

    void cancel(uint32_t seq) {
        const uint32_t* i = orders_.find(seq);
        if (!i) {
            return;
        }
        removeResting(*i);
    }

    [[nodiscard]] std::string print() const {
        std::stringstream ss;

        // Asks worst-to-best on top, so collect best-first then print reversed.
        auto askLevels = levels(stock_.bestAsk());
        for (auto it = askLevels.rbegin(); it != askLevels.rend(); ++it) {
            ss << it->first << " " << it->second << '\n';
        }
        for (const auto& [price, qty] : levels(stock_.bestBid())) {
            ss << " " << qty << " " << price << '\n';
        }
        return ss.str();
    }

private:
    template <typename F>
    void match(uint32_t i, F& onFill) {
        Order& o = pool_[i];
        const bool isBid = o.side == Side::Bid;
        while (o.quantity > 0) {
            uint32_t r = isBid ? stock_.bestAsk() : stock_.bestBid();
            if (r == NIL) {
                break;
            }

            Order& resting = pool_[r];
            bool crosses = isBid ? o.price >= resting.price : o.price <= resting.price;
            if (!crosses) {
                break;
            }

            int32_t qty = std::min(o.quantity, resting.quantity);
            o.quantity -= qty;
            resting.quantity -= qty;
            onFill(resting.price, qty, o.seq, resting.seq);

            if (resting.quantity == 0) {
                removeResting(r);
            }
        }
    }

    void removeResting(uint32_t i) {
        stock_.removeOrder(i);
        orders_.erase(pool_[i].seq);
        pool_.release(i);
    }

    // Walk one side best-to-worst via the intrusive links, summing per level.
    [[nodiscard]] std::vector<std::pair<int32_t, int64_t>> levels(uint32_t i) const {
        std::vector<std::pair<int32_t, int64_t>> out;
        for (; i != NIL; i = pool_[i].next) {
            const Order& o = pool_[i];
            if (out.empty() || out.back().first != o.price) {
                out.emplace_back(o.price, 0);
            }
            out.back().second += o.quantity;
        }
        return out;
    }

    OrderPool pool_; // declared first: stock_ refers to it
    Stock<Book> stock_;
    DirectMap<uint32_t, uint32_t> orders_; // seq -> pool index, resting orders only
};

} // namespace ll
