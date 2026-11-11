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
#include <bit>
#include "itch50.h"

#include <x86intrin.h>

#include "../book/Order.h"
#include "../book/PriceLevelBook.h"
#include "../book/SortedOrderBook.h"
#include "../book/Stock.h"
#include "../book/UnsortedOrderBook.h"
#include "../collections/DirectMap.h"
#include "../mux/Multiplexor.h"
#include "message_spec.h"

constexpr static bool DEBUG = false;
constexpr static bool LOG_MESSAGES_PROCESSED = false;

template <typename Msg>
[[nodiscard]] static Msg load_msg(const std::byte* p) noexcept {
    static_assert(std::is_trivially_copyable_v<Msg>);
    Msg m;
    std::memcpy(&m, p, sizeof(Msg));
    return m;
}

[[nodiscard]] constexpr uint64_t ntohll_(uint64_t v) noexcept {
      if constexpr (std::endian::native == std::endian::little) return std::byteswap(v);
      else return v;
}

[[nodiscard]] inline uint32_t orderRef(uint64_t netRef) noexcept {
      uint64_t v = ntohll_(netRef);
      assert(v != 0 && v <= UINT32_MAX);   // 0 is DirectMap's empty-slot marker
      return static_cast<uint32_t>(v);
}

[[nodiscard]] inline uint64_t tsc_start() noexcept {
    _mm_lfence();
    uint64_t t = __rdtsc();
    _mm_lfence();
    return t;
}

inline uint64_t tsc_end() noexcept {
    uint32_t cpuid;
    uint64_t t = __rdtscp(&cpuid);
    _mm_lfence();
    return t;
}

// Templated on the concrete book so every add/remove inlines. main() picks the
// instantiation at startup; see run<Book>() below.
template <typename Book>
class Itch50Parser {
public:
    using StockImpl = Stock<Book>;

    Itch50Parser(int numStocks, uint32_t numOrders) : pool(numOrders), orders(numOrders) {
        stocks.resize(static_cast<std::size_t>(numStocks));
    }

    // Each Stock holds &pool, so the parser must stay put.
    Itch50Parser(const Itch50Parser&) = delete;
    Itch50Parser& operator=(const Itch50Parser&) = delete;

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
        if (!stocks[locate]) stocks[locate].emplace(&pool);
    }

    void onStockTradingAction(const StockTradingActionMsg& msg) {

    }

    void onRegShoShortSaleMsg(const RegShoShortSaleMsg& msg) {

    }

    void onAddOrder(const AddOrderMsg& msg) {

        uint32_t seq = orderRef(msg.orderRefNum);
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

        o.init(seq, ntohl(msg.price), ntohl(msg.quantity), msg.side == 'B');

        addOrder(*s, i);
    }

    void onAddOrderAttr(const AddOrderAttrMsg& msg) {

        uint32_t seq = orderRef(msg.orderRefNum);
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

        o.init(seq, ntohl(msg.price), ntohl(msg.quantity), msg.side == 'B');

        addOrder(*s, i);
    }

    void onOrderExecuted(const OrderExecutedMsg& msg) {

        uint32_t seq = orderRef(msg.orderRefNum);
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

        uint32_t seq = orderRef(msg.orderRefNum);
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

        uint32_t seq = orderRef(msg.orderRefNum);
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

        uint32_t seq = orderRef(msg.orderRefNum);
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

        uint32_t origSeq = orderRef(msg.origOrderRefNum);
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
        uint32_t seq = orderRef(msg.newOrderRefNum);
        n.init(seq, ntohl(msg.price), ntohl(msg.quantity), isBid);
        addOrder(*s, i);
    }

    void onTrade(const TradeMsg& msg) {

    }

    void onCrossTrade(const CrossTradeMsg& msg) {

    }

    void assertEmpty() {
        for (const auto& s : stocks) {
            if (s) {
                assert(s->isEmpty());
            }
        }
    }

private:
    OrderPool pool;   // declared first: Stocks point into it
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

template <typename Handler>
class FileReader {
public:
    FileReader(Multiplexor& mux, const std::string& filename, Handler& handler)
        : file(filename, std::ios::binary), handler(handler) {
        if (!file) {
            throw std::runtime_error("Could not open ITCH file\n");
        }

        mux.registerCallback([this]() {
            poll();
        });
    }

private:
    void poll() {
        if (eof) return;

        // move any partial message to the front
        std::memmove(buf.data(), buf.data() + head, tail - head);
        tail -= head;
        head = 0;

        file.read(reinterpret_cast<char*>(buf.data() + tail),
            static_cast<std::streamsize>(buf.size() - tail));
        tail += static_cast<size_t>(file.gcount());
        if (file.eof()) eof = true;

        // hand off every complete message frame
        while (tail - head >= 2) {
            auto len = static_cast<size_t>(
                (std::to_integer<unsigned>(buf[head]) << 8) |
                std::to_integer<unsigned>(buf[head + 1]));
            if (tail - head < 2 + len) break; // partial message
            handler.onMessage(buf.data() + head + 2, len);
            head += 2 + len;
        }
    }

    std::ifstream file;
    Handler& handler;
    std::array<std::byte, 6 * 1024> buf{};
    size_t head = 0, tail = 0;
    bool eof = false;
};

class Itch50Application {
public:

    Itch50Application(Multiplexor& mux, std::string& file) : mux(mux), parser(10000, ORDERPOOL), reader(mux, file, *this) {}

    void onMessage(const std::byte* msg, size_t len) {
        parser.parse(msg, len);
        messagesProcessed++;
    }

    ~Itch50Application() {
        std::cout << messagesProcessed << '\n';
    }

private:
    Multiplexor& mux;
    Itch50Parser<PriceLevelBook> parser;
    FileReader<Itch50Application> reader;
    long messagesProcessed = 0;
};

template <typename Book>
int run(const char *bookName) {


    std::ifstream file("", std::ios::binary);
    if (!file) {
        std::cerr << "Could not open ITCH file\n";
        return 1;
    }

    return 0;
}

int main(int argc, char** argv) {

    Multiplexor mux;
    std::string file = "data/12302019.NASDAQ_ITCH50";
    Itch50Application app(mux, file);
    mux.run_loop();
    return 1;
}
