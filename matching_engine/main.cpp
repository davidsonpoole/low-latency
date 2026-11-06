#include <cstdint>
#include <functional>
#include <iostream>
#include <list>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <sstream>

class Order {
public:

    uint64_t sequence;
    uint32_t quantity;
    uint32_t price;
    uint8_t isBid;
};

class MatchingEngine {
public:

    template <typename F>
    uint32_t match(auto& set, Order& o, F exec_fn) {
        uint32_t execQty = 0;
        for (auto setIt = set.begin(); setIt != set.end();) {
            if (!o.quantity) break;
            auto& level = setIt->second;
            if (level.empty() || o.isBid ? o.price < level.begin()->price : o.price > level.begin()->price) break;
            for (auto it = level.begin(); it != level.end();) {
                if (!o.quantity) break;
                // match
                uint32_t quantity = std::min(o.quantity, it->quantity);
                execQty += quantity;
                it->quantity -= quantity;
                o.quantity -= quantity;
                exec_fn(it->price, quantity, o.sequence, it->sequence);
                if (it->quantity == 0) {
                    orderMap.erase(it->sequence);
                    it = level.erase(it);
                } else {
                    ++it;
                }
            }
            if (setIt->second.empty()) {
                setIt = set.erase(setIt);
            } else {
                ++setIt;
            }
        }
        return execQty;
    }

    template <typename F>
    void order(Order&& o, F exec_fn) {

        if (o.isBid) {
            match(asks, o, exec_fn);
        } else {
            match(bids, o, exec_fn);
        }
        if (o.quantity > 0) {
            // book
            auto& l = o.isBid ? bids[o.price] : asks[o.price];
            uint64_t sequence = o.sequence;
            auto it = l.insert(l.end(), o);
            orderMap[sequence] = it;
        }
    }

    void cancel(uint64_t sequence) {
        auto it = orderMap.find(sequence);
        if (it == orderMap.end()) {
            return;
        }

        uint32_t price = it->second->price;
        if (it->second->isBid) {

            auto l = bids.find(price);
            if (l == bids.end()) {
                throw std::runtime_error("Missing order");
            }
            l->second.erase(it->second);
            if (l->second.empty()) {
                bids.erase(l);
            }
        } else {
            auto l = asks.find(price);
            if (l == asks.end()) {
                throw std::runtime_error("Missing order");
            }
            l->second.erase(it->second);
            if (l->second.empty()) {
                asks.erase(l);
            }
        }
        orderMap.erase(it);
    }

    std::string print() {
        std::stringstream ss;
        for (auto it=asks.rbegin(); it != asks.rend(); ++it) {
            int sum = 0;
            auto& l = it->second;

            ss << l.begin()->price;

            for (auto lt=l.begin(); lt != l.end(); ++lt) {
                sum += lt->quantity;
            }

            ss << " " << sum << '\n';
        }
        for (auto it=bids.begin(); it != bids.end(); ++it) {
            int sum = 0;
            auto& l = it->second;

            for (auto lt=l.begin(); lt != l.end(); ++lt) {
                sum += lt->quantity;
            }

            ss << " " << sum << " " << l.begin()->price << '\n';
        }
        return ss.str();
    }
private:

    std::map<uint32_t, std::list<Order>, std::greater<>> bids;
    std::map<uint32_t, std::list<Order>> asks;
    std::unordered_map<uint64_t, std::list<Order>::iterator> orderMap;
};

void test_exec(uint32_t price, uint32_t quantity, uint64_t remover, uint64_t adder) {
    std::cout << "Order Executed! Price: " << price << " Quantity: " << quantity << " Remover: " << remover << " Adder: " << adder << std::endl;
}

void testOrder() {

    MatchingEngine me;
    uint64_t nextSequence = 1;
    me.order({nextSequence++, 10, 101, true}, test_exec);
    me.order({nextSequence++, 10, 102, true}, test_exec);
    me.order({nextSequence++, 10, 103, false}, test_exec);
    me.order({nextSequence++, 10, 104, false}, test_exec);
    std::cout << me.print();
}


int main() {

    testOrder();
}
