#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <span>
#include <vector>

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

// Appends one length-prefixed frame (type byte + message), the reader's wire format.
template <typename Msg>
void appendFrame(std::vector<std::byte>& stream, char type, const Msg& msg) {
    const auto len = static_cast<uint16_t>(1 + sizeof(Msg));
    stream.push_back(static_cast<std::byte>(len >> 8));
    stream.push_back(static_cast<std::byte>(len & 0xFF));
    stream.push_back(static_cast<std::byte>(type));
    const auto* p = reinterpret_cast<const std::byte*>(&msg);
    stream.insert(stream.end(), p, p + sizeof(Msg));
}

// Lookahead is only a cache hint: parsing with it must give the same book as without,
// and peekRef must never read past ahead, even when ahead ends mid-frame (as it does at
// the end of every reader buffer). Each ahead is copied into an exactly-sized heap
// block and cut short by a varying amount, so ASan flags any over-read.
void testLookaheadIsOnlyAHint() {
    std::vector<std::byte> stream;
    StockDirectoryMsg dir{};
    dir.stockLocate = be16(LOCATE);
    appendFrame(stream, 'R', dir);
    for (uint64_t ref = 1; ref <= 40; ref++) {
        AddOrderMsg a{};
        a.stockLocate = be16(LOCATE);
        a.orderRefNum = be64(ref);
        a.side = ref % 2 ? 'B' : 'S';
        a.quantity = be32(100);
        a.price = be32(static_cast<uint32_t>(5000 + ref % 5));
        appendFrame(stream, 'A', a);
    }
    for (uint64_t ref = 1; ref <= 40; ref += 3) {
        OrderDeleteMsg d{};
        d.stockLocate = be16(LOCATE);
        d.orderRefNum = be64(ref);
        appendFrame(stream, 'D', d);
    }
    for (uint64_t ref = 2; ref <= 40; ref += 3) {
        OrderReplaceMsg u{};
        u.stockLocate = be16(LOCATE);
        u.origOrderRefNum = be64(ref);
        u.newOrderRefNum = be64(ref + 1000);
        u.quantity = be32(10);
        u.price = be32(5001);
        appendFrame(stream, 'U', u);
    }

    Parser<ll::PriceLevelBook> plain(16, 1024);
    Parser<ll::PriceLevelBook> hinted(16, 1024);
    std::size_t at = 0;
    for (std::size_t n = 0; at < stream.size(); n++) {
        const std::size_t len = (std::to_integer<std::size_t>(stream[at]) << 8) |
                                std::to_integer<std::size_t>(stream[at + 1]);
        const std::byte* msg = stream.data() + at + 2;
        const std::size_t next = at + 2 + len;

        const std::size_t rest = stream.size() - next;
        const std::size_t cut = std::min(rest, n % 40); // 0..39 bytes short of the full rest
        std::vector<std::byte> ahead(stream.begin() + static_cast<std::ptrdiff_t>(next),
                                     stream.end() - static_cast<std::ptrdiff_t>(cut));

        plain.parse(msg, len);
        hinted.parse(msg, len, std::span<const std::byte>(ahead));
        assert(hinted.liveOrders() == plain.liveOrders());
        at = next;
    }
    assert(plain.liveOrders() == 40 - 14); // 14 deletes; replaces keep the count
    assert(hinted.liveOrders() == plain.liveOrders());

    // Empty and tiny lookaheads are fine too.
    Parser<ll::PriceLevelBook> edge(16, 1024);
    std::vector<std::byte> one{std::byte{0}};
    edge.parse(stream.data() + 2, 1 + sizeof(StockDirectoryMsg), {});
    edge.parse(stream.data() + 2, 1 + sizeof(StockDirectoryMsg), std::span<const std::byte>(one));
}

} // namespace

int main() {
    testLifecycle<ll::PriceLevelBook>();
    testLifecycle<ll::SortedOrderBook>();
    testLifecycle<ll::UnsortedOrderBook>();
    testTruncatedAndUnknownMessagesAreIgnored();
    testLookaheadIsOnlyAHint();
    std::cout << "ParserTest passed\n";
}
