#include <arpa/inet.h>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <type_traits>
#include <vector>
#include "itch50.h"
#include "message_spec.h"
#include "../book/UnsortedOrderBook.h"
#include "../book/SortedOrderBook.h"
#include "../book/OrderMapBook.h"
#include "../collections/DirectMap.h"

constexpr static bool DEBUG = false;
constexpr static bool LOG_MESSAGES_PROCESSED = false;

template <typename Msg>
[[nodiscard]] static Msg load_msg(const std::byte* p) noexcept {
    static_assert(std::is_trivially_copyable_v<Msg>);
    Msg m;
    std::memcpy(&m, p, sizeof(Msg));
    return m;
}

// Templated on the concrete book so every add/remove inlines. main() picks the
// instantiation at startup; see run<Book>() below.
template <typename Book>
class Itch50Parser {
public:
    using StockImpl = Stock<Book>;

    Itch50Parser(int numStocks, long numOrders) : orders(numOrders) {
        stocks.resize(numStocks);
    }

    void parse(const std::byte* buf, std::size_t len) {
        switch (static_cast<char>(buf[0])) {
            case 'S':
                if (len < 1 + sizeof(SystemEventMsg)) return;
                onSystemEvent(load_msg<SystemEventMsg>(buf+1));
                break;
            case 'R':
                if (len < 1 + sizeof(StockDirectoryMsg)) return;
                onStockDirectory(load_msg<StockDirectoryMsg>(buf+1));
                break;
            case 'H':
                if (len < 1 + sizeof(StockTradingActionMsg)) return;
                onStockTradingAction(load_msg<StockTradingActionMsg>(buf+1));
                break;
            case 'Y':
                if (len < 1 + sizeof(RegShoShortSaleMsg)) return;
                onRegShoShortSaleMsg(load_msg<RegShoShortSaleMsg>(buf+1));
                break;
            case 'A':
                if (len < 1 + sizeof(AddOrderMsg)) return;
                onAddOrder(load_msg<AddOrderMsg>(buf+1));
                break;
            case 'F':
                if (len < 1 + sizeof(AddOrderAttrMsg)) return;
                onAddOrderAttr(load_msg<AddOrderAttrMsg>(buf+1));
                break;
            case 'E':
                if (len < 1 + sizeof(OrderExecutedMsg)) return;
                onOrderExecuted(load_msg<OrderExecutedMsg>(buf+1));
                break;
            case 'C':
                if (len < 1 + sizeof(OrderExecutedWithPriceMsg)) return;
                onOrderExecutedWithPrice(load_msg<OrderExecutedWithPriceMsg>(buf+1));
                break;
            case 'X':
                if (len < 1 + sizeof(OrderCancelMsg)) return;
                onOrderCancel(load_msg<OrderCancelMsg>(buf+1));
                break;
            case 'D':
                if (len < 1 + sizeof(OrderDeleteMsg)) return;
                onOrderDelete(load_msg<OrderDeleteMsg>(buf+1));
                break;
            case 'U':
                if (len < 1 + sizeof(OrderReplaceMsg)) return;
                onOrderReplace(load_msg<OrderReplaceMsg>(buf+1));
                break;
            case 'P':
                if (len < 1 + sizeof(TradeMsg)) return;
                onTrade(load_msg<TradeMsg>(buf+1));
                break;
            case 'Q':
                if (len < 1 + sizeof(CrossTradeMsg)) return;
                onCrossTrade(load_msg<CrossTradeMsg>(buf+1));
                break;
            default: ;
        }
    }

    void onSystemEvent(const SystemEventMsg& msg) {
        switch (msg.eventCode) {
            case 'O':
                std::cout << "Start of messages\n";
                break;
            case 'S':
                std::cout << "Start of system hours\n";
                break;
            case 'Q':
                std::cout << "Start of market hours\n";
                break;
            case 'M':
                std::cout << "End of market hours\n";
                break;
            case 'E':
                std::cout << "End of system hours\n";
                break;
            case 'C':
                std::cout << "End of messages\n";
                break;
            default: ;
        }

    }


    void onStockDirectory(const StockDirectoryMsg& msg) {

        uint16_t locate = ntohs(msg.stockLocate);
        if (!stocks[locate]) stocks[locate].emplace();
    }

    void onStockTradingAction(const StockTradingActionMsg& msg) {

    }

    void onRegShoShortSaleMsg(const RegShoShortSaleMsg& msg) {

    }

    void onAddOrder(const AddOrderMsg& msg) {

        uint64_t seq = ntohll(msg.orderRefNum);
        if (DEBUG) {
            std::cout << "Adding order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg.stockLocate);

        auto& s = stocks[stockLocate];
        if (!s) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = pool.alloc();
        Order& o = pool[i];

        o.init(ntohll(msg.orderRefNum), ntohl(msg.price), ntohl(msg.quantity), msg.side == 'B');

        addOrder(*s, i);
    }

    void onAddOrderAttr(const AddOrderAttrMsg& msg) {

        uint64_t seq = ntohll(msg.orderRefNum);
        if (DEBUG) {
            std::cout << "Adding order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg.stockLocate);

        auto& s = stocks[stockLocate];
        if (!s) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = pool.alloc();
        Order& o = pool[i];

        o.init(ntohll(msg.orderRefNum), ntohl(msg.price), ntohl(msg.quantity), msg.side == 'B');

        addOrder(*s, i);
    }

    void onOrderExecuted(const OrderExecutedMsg& msg) {

        uint64_t seq = ntohll(msg.orderRefNum);
        if (DEBUG) {
            std::cout << "Executing order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg.stockLocate);

        auto& s = stocks[stockLocate];
        if (!s) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        Order& o = pool[i];

        o.quantity -= ntohl(msg.executedShares);
        if (o.quantity <= 0) {
            removeOrder(*s, i);
        }
    }

    void onOrderExecutedWithPrice(const OrderExecutedWithPriceMsg& msg) {

        uint64_t seq = ntohll(msg.orderRefNum);
        if (DEBUG) {
            std::cout << "Executing order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg.stockLocate);

        auto& s = stocks[stockLocate];
        if (!s) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        Order& o = pool[i];

        o.quantity -= ntohl(msg.executedShares);
        if (o.quantity <= 0) {
            removeOrder(*s, i);
        }
    }

    void onOrderCancel(const OrderCancelMsg& msg) {

        uint64_t seq = ntohll(msg.orderRefNum);
        if (DEBUG) {
            std::cout << "Cancelling order shares " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg.stockLocate);

        auto& s = stocks[stockLocate];
        if (!s) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        Order& o = pool[i];

        o.quantity -= ntohl(msg.cancelledShares);
        if (o.quantity <= 0) {
            removeOrder(*s, i);
        }
    }

    void onOrderDelete(const OrderDeleteMsg& msg) {

        uint64_t seq = ntohll(msg.orderRefNum);
        if (DEBUG) {
            std::cout << "Deleting order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg.stockLocate);

        auto& s = stocks[stockLocate];
        if (!s) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        removeOrder(*s, i);
    }

    void onOrderReplace(const OrderReplaceMsg& msg) {

        uint64_t origSeq = ntohll(msg.origOrderRefNum);
        if (DEBUG) {
            std::cout << "Replacing order " << origSeq << '\n';
        }

        uint16_t stockLocate = ntohs(msg.stockLocate);

        auto& s = stocks[stockLocate];
        if (!s) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(origSeq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        Order& old = pool[i];
        bool isBid = old.isBid;
        removeOrder(*s, i);

        i = pool.alloc();
        Order& n = pool[i];
        uint64_t seq = ntohll(msg.newOrderRefNum);
        n.init(seq, ntohl(msg.price), ntohl(msg.quantity), isBid);
        addOrder(*s, i);
    }

    void onTrade(const TradeMsg& msg) {

    }

    void onCrossTrade(const CrossTradeMsg& msg) {

    }

    void assertEmpty() {
        for (auto s : stocks) {
            if (s) {
                assert(s->isEmpty());
            }
        }
    }

private:
    std::vector<std::optional<StockImpl>> stocks;
    DirectMap<uint32_t> orders;
    long orderCount = 0;

    void addOrder(StockImpl& s, uint32_t i) {
        Order& o = pool[i];
        s.addOrder(i);
        orderCount++;
        orders.insert(o.seq, i);
    }

    void removeOrder(StockImpl& s, uint32_t i) {
        Order& o = pool[i];
        s.removeOrder(i);
        orderCount--;
        orders.erase(o.seq);
        pool.release(i);
    }
};

template <typename Book>
int run(const char *bookName) {

    std::cout << "Using " << bookName << '\n';

    Itch50Parser<Book> parser(10000, ORDERPOOL);

    std::array<std::byte, 1024> buf{};
    auto* raw = reinterpret_cast<char*>(buf.data());

    std::ifstream file("data/12302019.NASDAQ_ITCH50", std::ios::binary);
    if (!file) {
        std::cerr << "Could not open ITCH file\n";
        return 1;
    }

    auto start = std::chrono::high_resolution_clock::now();
    long messagesProcessed = 0;

    uint16_t msgLen;
    while (file.read(reinterpret_cast<char*>(&msgLen), 2)) {

        msgLen = ntohs(msgLen);

        if (msgLen > buf.size()) { std::cerr << "Truncated file"; return 1; }

        if (!file.read(raw, msgLen)) break;

        parser.parse(buf.data(), msgLen);
        messagesProcessed++;
        if (LOG_MESSAGES_PROCESSED && messagesProcessed % 1000000 == 0) {
            std::cout << messagesProcessed << " messages processed.\n";
        }
    }

    parser.assertEmpty();

    auto end = std::chrono::high_resolution_clock::now();

    auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);

    std::cout << "Processed " << messagesProcessed << " messages. Elapsed time: " << elapsed.count() << "ns. Time per message: " << (double) elapsed.count() / (double) messagesProcessed << "ns" << std::endl;

    return 0;
}

int main(int argc, char** argv) {

    const char *bookName = argc > 1 ? argv[1] : "OrderMapBook";

    if (std::strcmp(bookName, "SortedOrderBook") == 0) {
        return run<SortedOrderBook>(bookName);
    }
    if (std::strcmp(bookName, "UnsortedOrderBook") == 0) {
        return run<UnsortedOrderBook>(bookName);
    }
    if (std::strcmp(bookName, "OrderMapBook") == 0) {
        return run<OrderMapBook>(bookName);
    }

    std::cerr << "No suitable order book: " << bookName << '\n';
    return 1;
}
