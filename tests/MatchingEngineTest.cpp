#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "matching_engine/MatchingEngine.h"

using ll::MatchingEngine;
using ll::Side;

namespace {

struct Fill {
    int32_t price;
    int32_t quantity;
    uint32_t remover;
    uint32_t adder;
};

void testMatch() {
    MatchingEngine<> me(1024);
    std::vector<Fill> fills;
    auto rec = [&](int32_t p, int32_t q, uint32_t rm, uint32_t ad) {
        fills.push_back({p, q, rm, ad});
    };

    me.order(1, 103, 10, Side::Ask, rec);
    me.order(2, 103, 5, Side::Ask, rec); // same level, queued behind seq 1
    me.order(3, 104, 10, Side::Ask, rec);

    // Buy 30 @ 103: fills seq 1 then seq 2 (time priority), rests 15 @ 103.
    me.order(4, 103, 30, Side::Bid, rec);
    assert(fills.size() == 2);
    assert(fills[0].adder == 1 && fills[0].quantity == 10 && fills[0].price == 103);
    assert(fills[1].adder == 2 && fills[1].quantity == 5);
    assert(fills[0].remover == 4 && fills[1].remover == 4);
    assert(me.print() == "104 10\n 15 103\n");

    // Sell 20 @ 100: trades at the resting bid's price (103), not 100, then
    // rests the remaining 5 @ 100 on the ask side.
    fills.clear();
    me.order(5, 100, 20, Side::Ask, rec);
    assert(fills.size() == 1 && fills[0].price == 103 && fills[0].quantity == 15);
    assert(me.print() == "104 10\n100 5\n");
}

void testCancel() {
    MatchingEngine<> me(1024);
    auto none = [](int32_t, int32_t, uint32_t, uint32_t) { assert(false && "unexpected fill"); };

    me.order(1, 101, 10, Side::Bid, none);
    me.order(2, 101, 7, Side::Bid, none);
    me.cancel(1);
    me.cancel(1);  // already gone: no-op
    me.cancel(99); // never existed: no-op
    assert(me.print() == " 7 101\n");

    me.cancel(2);
    assert(me.print().empty());
}

} // namespace

int main() {
    testMatch();
    testCancel();
    std::cout << "MatchingEngineTest passed\n";
}
