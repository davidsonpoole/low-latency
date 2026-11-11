#include <cstdint>
#include <iostream>

#include "matching_engine/MatchingEngine.h"

int main() {
    using ll::Side;

    ll::MatchingEngine<> engine(1024);
    uint32_t seq = 1;
    auto log = [](int32_t price, int32_t qty, uint32_t remover, uint32_t adder) {
        std::cout << "Order Executed! Price: " << price << " Quantity: " << qty
                  << " Remover: " << remover << " Adder: " << adder << '\n';
    };

    engine.order(seq++, 101, 10, Side::Bid, log);
    engine.order(seq++, 102, 10, Side::Bid, log);
    engine.order(seq++, 103, 10, Side::Ask, log);
    engine.order(seq++, 104, 10, Side::Ask, log);
    std::cout << engine.print();
}
