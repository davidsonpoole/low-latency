#pragma once

#include <cstdint>

#include "collections/Nil.h"

namespace ll {

enum class Side : uint8_t { Bid, Ask };

struct Order {
    uint32_t seq;
    int32_t price;
    int32_t quantity;
    uint32_t prev; // while live: book list links; while free: next = free-list link
    uint32_t next;
    Side side;

    // Slots are recycled by OrderPool, so this is a reset rather than a constructor. It leaves
    // prev/next alone: alloc() has already cleared them.
    void init(uint32_t newSeq, int32_t newPrice, int32_t newQuantity, Side newSide) {
        seq = newSeq;
        price = newPrice;
        quantity = newQuantity;
        side = newSide;
    }
};

// Price-time priority: better price first, then earlier seq. Both orders must be on the same side.
[[nodiscard]] inline bool isMoreAggressive(const Order& a, const Order& b) noexcept {
    if (a.price == b.price) {
        return a.seq < b.seq;
    }
    return a.side == Side::Bid ? a.price > b.price : a.price < b.price;
}

} // namespace ll
