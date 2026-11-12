#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>

#include "book/PriceLevelBook.h"
#include "book/SortedOrderBook.h"
#include "book/UnsortedOrderBook.h"
#include "itch50/Parser.h"

using namespace ll::itch50;

namespace {

constexpr uint16_t LOCATE = 7;

template <typename Book, typename Msg>
void feed(Parser<Book>& parser, char type, const Msg& msg) {
    std::array<std::byte, 1 + sizeof(Msg)> buf;
    buf[0] = static_cast<std::byte>(type);
    std::memcpy(buf.data() + 1, &msg, sizeof(Msg));
    parser.parse(buf.data(), buf.size());
}

uint16_t be16(uint16_t v) { return fromBigEndian(v); }
uint32_t be32(uint32_t v) { return fromBigEndian(v); }
uint64_t be64(uint64_t v) { return fromBigEndian(v); }

template <typename Book>
void add(Parser<Book>& parser, uint64_t ref, char side, uint32_t qty, uint32_t price) {
    AddOrderMsg m{};
    m.stockLocate = be16(LOCATE);
    m.orderRefNum = be64(ref);
    m.side = side;
    m.quantity = be32(qty);
    m.price = be32(price);
    feed(parser, 'A', m);
}

template <typename Book>
void testLifecycle() {
    Parser<Book> parser(16, 1024);

    StockDirectoryMsg dir{};
    dir.stockLocate = be16(LOCATE);
    feed(parser, 'R', dir);
    assert(parser.isEmpty());

    add(parser, 1, 'B', 100, 5000);
    add(parser, 2, 'S', 50, 5100);
    assert(parser.liveOrders() == 2 && !parser.isEmpty());

    // Partial execution keeps the order; the remainder removes it.
    OrderExecutedMsg exec{};
    exec.stockLocate = be16(LOCATE);
    exec.orderRefNum = be64(1);
    exec.executedShares = be32(40);
    feed(parser, 'E', exec);
    assert(parser.liveOrders() == 2);

    OrderCancelMsg cancel{};
    cancel.stockLocate = be16(LOCATE);
    cancel.orderRefNum = be64(1);
    cancel.cancelledShares = be32(60);
    feed(parser, 'X', cancel);
    assert(parser.liveOrders() == 1);

    // Replace swaps the reference number and keeps the side.
    OrderReplaceMsg replace{};
    replace.stockLocate = be16(LOCATE);
    replace.origOrderRefNum = be64(2);
    replace.newOrderRefNum = be64(3);
    replace.quantity = be32(25);
    replace.price = be32(5200);
    feed(parser, 'U', replace);
    assert(parser.liveOrders() == 1);

    OrderDeleteMsg del{};
    del.stockLocate = be16(LOCATE);
    del.orderRefNum = be64(3);
    feed(parser, 'D', del);
    assert(parser.liveOrders() == 0 && parser.isEmpty());
}

void testTruncatedAndUnknownMessagesAreIgnored() {
    Parser<ll::PriceLevelBook> parser(16, 1024);

    StockDirectoryMsg dir{};
    dir.stockLocate = be16(LOCATE);
    feed(parser, 'R', dir);

    std::array<std::byte, 4> shortAdd{static_cast<std::byte>('A')};
    parser.parse(shortAdd.data(), shortAdd.size());

    std::array<std::byte, 4> unknown{static_cast<std::byte>('?')};
    parser.parse(unknown.data(), unknown.size());

    assert(parser.liveOrders() == 0);
}

} // namespace

int main() {
    testLifecycle<ll::PriceLevelBook>();
    testLifecycle<ll::SortedOrderBook>();
    testLifecycle<ll::UnsortedOrderBook>();
    testTruncatedAndUnknownMessagesAreIgnored();
    std::cout << "ParserTest passed\n";
}
