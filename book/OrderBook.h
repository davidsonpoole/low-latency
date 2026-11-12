#pragma once

#include <concepts>
#include <cstdint>

#include "book/OrderPool.h"

namespace ll {

// What Stock needs from one side of a book. Checked at compile time, with no vtable.
template <typename B>
concept OrderBook =
    std::default_initializable<B> && requires(B book, const B constBook, OrderPool& pool, uint32_t i) {
        book.add(pool, i);
        book.remove(pool, i);
        { constBook.isEmpty() } -> std::same_as<bool>;
    };

// A book that can also report its best resting order, which matching requires.
template <typename B>
concept PriceTimeBook = OrderBook<B> && requires(const B book) {
    { book.front() } -> std::same_as<uint32_t>;
};

} // namespace ll
