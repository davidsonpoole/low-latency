#pragma once

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "book/Order.h"
#include "collections/HugePageAllocator.h"
#include "collections/Nil.h"

namespace ll {

// Fixed-capacity slab of Orders addressed by uint32_t index. Free slots are
// chained through Order::next, so alloc/release are O(1) with no heap traffic.
class OrderPool {
public:
    explicit OrderPool(uint32_t cap) : slots_(cap) {
        for (uint32_t i = 0; i + 1 < cap; i++) {
            slots_[i].next = i + 1;
        }
        slots_[cap - 1].next = NIL;
        free_ = 0;
    }

    uint32_t alloc() {
        uint32_t i = free_;
        if (i == NIL) {
            throw std::runtime_error("order pool exhausted");
        }
        free_ = slots_[i].next;
        slots_[i].prev = NIL;
        slots_[i].next = NIL;
        return i;
    }

    void release(uint32_t i) {
        slots_[i].next = free_;
        free_ = i;
    }

    Order& operator[](uint32_t i) { return slots_[i]; }
    const Order& operator[](uint32_t i) const { return slots_[i]; }

private:
    std::vector<Order, HugePageAllocator<Order>> slots_;
    uint32_t free_ = NIL;
};

} // namespace ll
