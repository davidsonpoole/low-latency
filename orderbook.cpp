#include <arpa/inet.h>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>
#include "OrderBook.h"
#include "message_spec.h"
#include "UnsortedOrderBook.h"
#include "SortedOrderBook.h"
#include "OrderMapBook.h"
#include "DirectMap.h"

constexpr static bool DEBUG = false;
constexpr static bool LOG_MESSAGES_PROCESSED = false;


// Templated on the concrete book so every add/remove inlines. main() picks the
// instantiation at startup; see run<Book>() below.
template <typename Book>
class Itch50Parser {
public:
    using StockImpl = Stock<Book>;

    Itch50Parser(int numStocks, long numOrders) : orders(numOrders) {
        stocks.resize(numStocks);
    }

    void parse(char * buf) {
        switch (buf[0]) {
            case 'S':
                onSystemEvent(reinterpret_cast<SystemEventMsg*>(buf+1));
                break;
            case 'R':
                onStockDirectory(reinterpret_cast<StockDirectoryMsg*>(buf+1));
                break;
            case 'H':
                onStockTradingAction(reinterpret_cast<StockTradingActionMsg*>(buf+1));
                break;
            case 'Y':
                onRegShoShortSaleMsg(reinterpret_cast<RegShoShortSaleMsg*>(buf+1));
                break;
            case 'A':
                onAddOrder(reinterpret_cast<AddOrderMsg*>(buf+1));
                break;
            case 'F':
                onAddOrderAttr(reinterpret_cast<AddOrderAttrMsg*>(buf+1));
                break;
            case 'E':
                onOrderExecuted(reinterpret_cast<OrderExecutedMsg*>(buf+1));
                break;
            case 'C':
                onOrderExecutedWithPrice(reinterpret_cast<OrderExecutedWithPriceMsg*>(buf+1));
                break;
            case 'X':
                onOrderCancel(reinterpret_cast<OrderCancelMsg*>(buf+1));
                break;
            case 'D':
                onOrderDelete(reinterpret_cast<OrderDeleteMsg*>(buf+1));
                break;
            case 'U':
                onOrderReplace(reinterpret_cast<OrderReplaceMsg*>(buf+1));
                break;
            case 'P':
                onTrade(reinterpret_cast<TradeMsg*>(buf+1));
                break;
            case 'Q':
                onCrossTrade(reinterpret_cast<CrossTradeMsg*>(buf+1));
                break;
        }
    }

    void onSystemEvent(SystemEventMsg* msg) {
        switch (msg->eventCode) {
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
        }

    }


    void onStockDirectory(StockDirectoryMsg* msg) {

        uint16_t locate = ntohs(msg->stockLocate);
        StockImpl *s = stocks[locate];
        if (s == nullptr) {
            stocks[locate] = new StockImpl();
        }
    }

    void onStockTradingAction(StockTradingActionMsg* msg) {

    }

    void onRegShoShortSaleMsg(RegShoShortSaleMsg* msg) {

    }

    void onAddOrder(AddOrderMsg* msg) {

        uint64_t seq = ntohll(msg->orderRefNum);
        if (DEBUG) {
            std::cout << "Adding order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg->stockLocate);

        StockImpl *s = stocks[stockLocate];
        if (s == nullptr) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = pool.alloc();
        Order& o = pool[i];

        o.init(ntohll(msg->orderRefNum), ntohl(msg->price), ntohl(msg->quantity), msg->side == 'B');

        addOrder(s, i);
    }

    void onAddOrderAttr(AddOrderAttrMsg* msg) {

        uint64_t seq = ntohll(msg->orderRefNum);
        if (DEBUG) {
            std::cout << "Adding order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg->stockLocate);

        StockImpl *s = stocks[stockLocate];
        if (s == nullptr) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = pool.alloc();
        Order& o = pool[i];

        o.init(ntohll(msg->orderRefNum), ntohl(msg->price), ntohl(msg->quantity), msg->side == 'B');

        addOrder(s, i);
    }

    void onOrderExecuted(OrderExecutedMsg* msg) {

        uint64_t seq = ntohll(msg->orderRefNum);
        if (DEBUG) {
            std::cout << "Executing order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg->stockLocate);

        StockImpl *s = stocks[stockLocate];
        if (s == nullptr) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        Order& o = pool[i];

        o.quantity -= ntohl(msg->executedShares);
        if (o.quantity <= 0) {
            removeOrder(s, i);
        }
    }

    void onOrderExecutedWithPrice(OrderExecutedWithPriceMsg* msg) {

        uint64_t seq = ntohll(msg->orderRefNum);
        if (DEBUG) {
            std::cout << "Executing order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg->stockLocate);

        StockImpl *s = stocks[stockLocate];
        if (s == nullptr) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        Order& o = pool[i];

        o.quantity -= ntohl(msg->executedShares);
        if (o.quantity <= 0) {
            removeOrder(s, i);
        }
    }

    void onOrderCancel(OrderCancelMsg* msg) {

        uint64_t seq = ntohll(msg->orderRefNum);
        if (DEBUG) {
            std::cout << "Cancelling order shares " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg->stockLocate);

        StockImpl *s = stocks[stockLocate];
        if (s == nullptr) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        Order& o = pool[i];

        o.quantity -= ntohl(msg->cancelledShares);
        if (o.quantity <= 0) {
            removeOrder(s, i);
        }
    }

    void onOrderDelete(OrderDeleteMsg* msg) {

        uint64_t seq = ntohll(msg->orderRefNum);
        if (DEBUG) {
            std::cout << "Deleting order " << seq << '\n';
        }

        uint16_t stockLocate = ntohs(msg->stockLocate);

        StockImpl *s = stocks[stockLocate];
        if (s == nullptr) {
            std::cout << "Stock not found\n";
            return;
        }

        uint32_t i = orders.find(seq);

        if (i == NIL) {
            std::cout << "Order not in map\n";
            return;
        }

        removeOrder(s, i);
    }

    void onOrderReplace(OrderReplaceMsg* msg) {

        uint64_t origSeq = ntohll(msg->origOrderRefNum);
        if (DEBUG) {
            std::cout << "Replacing order " << origSeq << '\n';
        }

        uint16_t stockLocate = ntohs(msg->stockLocate);

        StockImpl *s = stocks[stockLocate];
        if (s == nullptr) {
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
        removeOrder(s, i);

        i = pool.alloc();
        Order& n = pool[i];
        uint64_t seq = ntohll(msg->newOrderRefNum);
        n.init(seq, ntohl(msg->price), ntohl(msg->quantity), isBid);
        addOrder(s, i);
    }

    void onTrade(TradeMsg* msg) {

    }

    void onCrossTrade(CrossTradeMsg* msg) {

    }

    void assertEmpty() {
        for (auto& s : stocks) {
            if (s) {
                assert(s->isEmpty());
            }
        }
    }

private:
    std::vector<StockImpl*> stocks;
    DirectMap<uint32_t> orders;
    long orderCount = 0;

    void addOrder(StockImpl *s, uint32_t i) {
        Order& o = pool[i];
        s->addOrder(i);
        orderCount++;
        orders.insert(o.seq, i);
    }

    void removeOrder(StockImpl *s, uint32_t i) {
        Order& o = pool[i];
        s->removeOrder(i);
        orderCount--;
        orders.erase(o.seq);
        pool.release(i);
    }
};

template <typename Book>
int run(const char *bookName) {

    std::cout << "Using " << bookName << '\n';

    Itch50Parser<Book> parser(10000, ORDERPOOL);

    char *buf = (char*) malloc(1024);

    std::ifstream file("12302019.NASDAQ_ITCH50", std::ios::binary);
    if (!file) {
        std::cerr << "Could not open ITCH file\n";
        return 1;
    }

    auto start = std::chrono::high_resolution_clock::now();
    long messagesProcessed = 0;

    uint16_t msgLen;
    while (file.read(reinterpret_cast<char*>(&msgLen), 2)) {

        msgLen = ntohs(msgLen);

        file.read(buf, msgLen);

        parser.parse(buf);
        messagesProcessed++;
        if (LOG_MESSAGES_PROCESSED && messagesProcessed % 1000000 == 0) {
            std::cout << messagesProcessed << " messages processed.\n";
        }
    }
    free(buf);

    parser.assertEmpty();

    auto end = std::chrono::high_resolution_clock::now();

    auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);

    std::cout << "Processed " << messagesProcessed << " messages. Elapsed time: " << elapsed.count() << "ns. Time per message: " << (double) elapsed.count() / messagesProcessed << "ns" << std::endl;

    return 0;
}

int main(int argc, char** argv) {

    const char *bookName = argc > 1 ? argv[1] : "SortedOrderBook";

    if (std::strcmp(bookName, "SortedOrderBook") == 0) {
        return run<SortedOrderBook>(bookName);
    } else if (std::strcmp(bookName, "UnsortedOrderBook") == 0) {
        return run<UnsortedOrderBook>(bookName);
    } else if (std::strcmp(bookName, "OrderMapBook") == 0) {
        return run<OrderMapBook>(bookName);
    }

    std::cerr << "No suitable order book: " << bookName << '\n';
    return 1;
}
