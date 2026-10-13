#include <arpa/inet.h>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include "OrderBook.h"
#include "message_spec.h"
#include "UnsortedOrderBook.h"
#include "SortedOrderBook.h"
#include "OrderMapBook.h"

constexpr static bool DEBUG = false;
constexpr static bool LOG_MESSAGES_PROCESSED = false;

constexpr static long ORDERPOOL = 4L * 1024 * 1024;
Order *pool;

Order *newOrder() {
    Order *o = pool;
    if (o == nullptr) {
        throw std::runtime_error("Out of memory!\n");
    }
    pool = pool->next;

    o->clear();

    return o;
}

void freeOrder(Order *o) {
    o->next = pool;
    pool = o;
}

// Templated on the concrete book so every add/remove inlines. main() picks the
// instantiation at startup; see run<Book>() below.
template <typename Book>
class Itch50Parser {
public:
    using StockImpl = Stock<Book>;

    Itch50Parser(int numStocks, long numOrders) {
        stocks.resize(numStocks);
        orders.reserve(numOrders);

        for (long i=0; i<numOrders; i++) {
            Order *o = new Order();
            o->next = pool;
            pool = o;
        }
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

        Order *o = newOrder();

        o->init(ntohll(msg->orderRefNum), ntohl(msg->price), ntohl(msg->quantity), msg->side == 'B');
        addOrder(s, o);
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

        Order *o = newOrder();
        o->init(ntohll(msg->orderRefNum), ntohl(msg->price), ntohl(msg->quantity), msg->side == 'B');
        addOrder(s, o);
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
        if (orders.find(seq) == orders.end()) {
            std::cout << "Order not in map\n";
            return;
        }

        Order *o = orders[seq];

        o->_quantity -= ntohl(msg->executedShares);
        if (o->_quantity <= 0) {
            removeOrder(s, o);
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
        if (orders.find(seq) == orders.end()) {
            std::cout << "Order not in map\n";
            return;
        }

        Order *o = orders[seq];
        o->_quantity -= ntohl(msg->executedShares);
        if (o->_quantity <= 0) {
            removeOrder(s, o);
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
        if (orders.find(seq) == orders.end()) {
            std::cout << "Order not in map\n";
            return;
        }

        Order *o = orders[seq];
        o->_quantity -= ntohl(msg->cancelledShares);
        if (o->_quantity <= 0) {
            removeOrder(s, o);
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
        if (orders.find(seq) == orders.end()) {
            std::cout << "Order not in map\n";
            return;
        }
        Order *o = orders[seq];
        removeOrder(s, o);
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
        if (orders.find(origSeq) == orders.end()) {
            std::cout << "Order not in map\n";
            return;
        }

        Order *old = orders[origSeq];
        bool isBid = old->_isBid;
        removeOrder(s, old);

        Order *n = newOrder();
        uint64_t seq = ntohll(msg->newOrderRefNum);
        n->init(seq, ntohl(msg->price), ntohl(msg->quantity), isBid);
        addOrder(s, n);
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
    std::unordered_map<uint64_t, Order*> orders;
    long orderCount = 0;

    void addOrder(StockImpl *s, Order *o) {
        s->addOrder(o);
        orderCount++;
        orders[o->_sequence] = o;
    }

    void removeOrder(StockImpl *s, Order* o) {
        s->removeOrder(o);
        orderCount--;
        orders.erase(o->_sequence);
        freeOrder(o);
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
