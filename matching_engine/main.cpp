#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "../book/Order.h"
#include "../book/SortedOrderBook.h"
#include "../book/Stock.h"
#include "../collections/DirectMap.h"

// Single-instrument price-time matching engine built on the shared book code.
// Book must keep price-time order and expose front(); see Stock::bestBid().
template <typename Book = SortedOrderBook>
class MatchingEngine {
public:
    // capacity: max resting orders; must be a power of two (DirectMap mask).
    explicit MatchingEngine(uint32_t capacity)
        : pool(capacity), stock(&pool), orders(capacity) {}

    // Stock holds &pool, so the engine must stay put.
    MatchingEngine(const MatchingEngine&) = delete;
    MatchingEngine& operator=(const MatchingEngine&) = delete;

    // exec_fn(price, quantity, removerSeq, adderSeq) is called per fill.
    // seq must be nonzero (DirectMap's empty marker) and increasing (time priority).
    template <typename F>
    void order(uint32_t seq, int32_t price, int32_t quantity, bool isBid, F exec_fn) {
        assert(seq != 0);
        uint32_t i = pool.alloc();
        pool[i].init(seq, price, quantity, isBid);

        match(i, exec_fn);

        if (pool[i].quantity > 0) {
            stock.addOrder(i);
            orders.insert(seq, i);
        } else {
            pool.release(i);
        }
    }

    void cancel(uint32_t seq) {
        uint32_t i = orders.find(seq);
        if (i == NIL) {
            return;
        }
        removeResting(i);
    }

    std::string print() const {
        std::stringstream ss;

        // Asks worst-to-best on top, so collect best-first then print reversed.
        auto askLevels = levels(stock.bestAsk());
        for (auto it = askLevels.rbegin(); it != askLevels.rend(); ++it) {
            ss << it->first << " " << it->second << '\n';
        }
        for (const auto& [price, qty] : levels(stock.bestBid())) {
            ss << " " << qty << " " << price << '\n';
        }
        return ss.str();
    }

private:
    OrderPool pool;   // declared first: stock points into it
    Stock<Book> stock;
    DirectMap<uint32_t> orders;   // seq -> pool index, resting orders only

    template <typename F>
    void match(uint32_t i, F exec_fn) {
        Order& o = pool[i];
        while (o.quantity > 0) {
            uint32_t r = o.isBid ? stock.bestAsk() : stock.bestBid();
            if (r == NIL) break;

            Order& resting = pool[r];
            bool crosses = o.isBid ? o.price >= resting.price : o.price <= resting.price;
            if (!crosses) break;

            int32_t qty = std::min(o.quantity, resting.quantity);
            o.quantity -= qty;
            resting.quantity -= qty;
            exec_fn(resting.price, qty, o.seq, resting.seq);

            if (resting.quantity == 0) {
                removeResting(r);
            }
        }
    }

    void removeResting(uint32_t i) {
        stock.removeOrder(i);
        orders.erase(pool[i].seq);
        pool.release(i);
    }

    // Walk one side best-to-worst via the intrusive links, summing per level.
    std::vector<std::pair<int32_t, int64_t>> levels(uint32_t i) const {
        std::vector<std::pair<int32_t, int64_t>> out;
        for (; i != NIL; i = pool[i].next) {
            const Order& o = pool[i];
            if (out.empty() || out.back().first != o.price) {
                out.emplace_back(o.price, 0);
            }
            out.back().second += o.quantity;
        }
        return out;
    }
};

struct Fill {
    int32_t price;
    int32_t quantity;
    uint32_t remover;
    uint32_t adder;
};

void testOrder() {
    MatchingEngine<> me(1024);
    uint32_t seq = 1;
    auto log = [](int32_t price, int32_t qty, uint32_t remover, uint32_t adder) {
        std::cout << "Order Executed! Price: " << price << " Quantity: " << qty
                  << " Remover: " << remover << " Adder: " << adder << '\n';
    };
    me.order(seq++, 101, 10, true, log);
    me.order(seq++, 102, 10, true, log);
    me.order(seq++, 103, 10, false, log);
    me.order(seq++, 104, 10, false, log);
    std::cout << me.print();
}

void testMatch() {
    MatchingEngine<> me(1024);
    std::vector<Fill> fills;
    auto rec = [&](int32_t p, int32_t q, uint32_t rm, uint32_t ad) { fills.push_back({p, q, rm, ad}); };

    me.order(1, 103, 10, false, rec);
    me.order(2, 103, 5, false, rec);    // same level, queued behind seq 1
    me.order(3, 104, 10, false, rec);

    // Buy 30 @ 103: fills seq 1 then seq 2 (time priority), rests 15 @ 103.
    me.order(4, 103, 30, true, rec);
    assert(fills.size() == 2);
    assert(fills[0].adder == 1 && fills[0].quantity == 10 && fills[0].price == 103);
    assert(fills[1].adder == 2 && fills[1].quantity == 5);
    assert(fills[0].remover == 4 && fills[1].remover == 4);
    assert(me.print() == "104 10\n 15 103\n");

    // Sell 20 @ 100: trades at the resting bid's price (103), not 100, then
    // rests the remaining 5 @ 100 on the ask side.
    fills.clear();
    me.order(5, 100, 20, false, rec);
    assert(fills.size() == 1 && fills[0].price == 103 && fills[0].quantity == 15);
    assert(me.print() == "104 10\n100 5\n");
    std::cout << "testMatch passed\n";
}

void testCancel() {
    MatchingEngine<> me(1024);
    auto none = [](int32_t, int32_t, uint32_t, uint32_t) { assert(false && "unexpected fill"); };

    me.order(1, 101, 10, true, none);
    me.order(2, 101, 7, true, none);
    me.cancel(1);
    me.cancel(1);    // already gone: no-op
    me.cancel(99);   // never existed: no-op
    assert(me.print() == " 7 101\n");

    me.cancel(2);
    assert(me.print().empty());
    std::cout << "testCancel passed\n";
}

int main() {
    testOrder();
    testMatch();
    testCancel();
}
