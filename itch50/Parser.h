#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <type_traits>
#include <vector>

#include "book/Order.h"
#include "book/OrderBook.h"
#include "book/OrderPool.h"
#include "book/Stock.h"
#include "collections/DirectMap.h"
#include "collections/HugePageAllocator.h"
#include "itch50/Endian.h"
#include "itch50/Messages.h"

namespace ll::itch50 {

template <typename Msg>
[[nodiscard]] Msg loadMsg(const std::byte* p) noexcept {
    static_assert(std::is_trivially_copyable_v<Msg>);
    Msg m;
    std::memcpy(&m, p, sizeof(Msg));
    return m;
}

// Decodes ITCH 5.0 messages and applies them to per-stock books. Templated on the
// concrete book so every add/remove inlines.
template <OrderBook Book>
class Parser {
public:
    using StockImpl = Stock<Book>;
    std::size_t peakLiveOrders_ = 0;

    Parser(std::size_t maxStocks, uint32_t maxOrders)
        : pool_(maxOrders), stocks_(maxStocks), orders_(maxOrders*4) {
    }

    // Each Stock refers to pool_, so the parser must stay put.
    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;

    // Types not listed here don't change the book and are ignored.
    void parse(const std::byte* buf, std::size_t len) {
        switch (static_cast<char>(buf[0])) {
        case 'S': return handle<SystemEventMsg>(buf, len);
        case 'R': return handle<StockDirectoryMsg>(buf, len);
        case 'A': return handle<AddOrderMsg>(buf, len);
        case 'F': return handle<AddOrderAttrMsg>(buf, len);
        case 'E': return handle<OrderExecutedMsg>(buf, len);
        case 'C': return handle<OrderExecutedWithPriceMsg>(buf, len);
        case 'X': return handle<OrderCancelMsg>(buf, len);
        case 'D': return handle<OrderDeleteMsg>(buf, len);
        case 'U': return handle<OrderReplaceMsg>(buf, len);
        default: return;
        }
    }

    [[nodiscard]] std::size_t liveOrders() const noexcept { return liveOrders_; }

    [[nodiscard]] bool isEmpty() const {
        for (const auto& stock : stocks_) {
            if (stock && !stock->isEmpty()) {
                return false;
            }
        }
        return true;
    }

private:
    // Overload resolution on Msg picks the handler at compile time.
    template <typename Msg>
    void handle(const std::byte* buf, std::size_t len) {
        if (len < 1 + sizeof(Msg)) {
            return;
        }
        on(loadMsg<Msg>(buf + 1));
    }

    void on(const SystemEventMsg& msg) {
        switch (msg.eventCode) {
        case 'O': std::cout << "Start of messages\n"; break;
        case 'S': std::cout << "Start of system hours\n"; break;
        case 'Q': std::cout << "Start of market hours\n"; break;
        case 'M': std::cout << "End of market hours\n"; break;
        case 'E': std::cout << "End of system hours\n"; break;
        case 'C': std::cout << "End of messages\n"; break;
        default: break;
        }
    }

    void on(const StockDirectoryMsg& msg) {
        auto& stock = stocks_[fromBigEndian(msg.stockLocate)];
        if (!stock) {
            stock.emplace(pool_);
        }
    }

    void on(const AddOrderMsg& msg) { addFrom(msg); }
    void on(const AddOrderAttrMsg& msg) { addFrom(msg); }

    void on(const OrderExecutedMsg& msg) {
        reduce(msg.stockLocate, msg.orderRefNum, msg.executedShares);
    }

    void on(const OrderExecutedWithPriceMsg& msg) {
        reduce(msg.stockLocate, msg.orderRefNum, msg.executedShares);
    }

    void on(const OrderCancelMsg& msg) {
        reduce(msg.stockLocate, msg.orderRefNum, msg.cancelledShares);
    }

    void on(const OrderDeleteMsg& msg) {
        StockImpl* stock = findStock(msg.stockLocate);
        if (!stock) {
            return;
        }
        const Found f = findOrder(msg.orderRefNum);
        if (f.order != NIL) {
            removeOrder(*stock, f);
        }
    }

    void on(const OrderReplaceMsg& msg) {
        StockImpl* stock = findStock(msg.stockLocate);
        if (!stock) {
            return;
        }
        const Found f = findOrder(msg.origOrderRefNum);
        if (f.order == NIL) {
            return;
        }

        const Side side = pool_[f.order].side;
        removeOrder(*stock, f);
        addOrder(*stock, orderRef(msg.newOrderRefNum), msg.price, msg.quantity, side);
    }

    template <typename Msg>
    void addFrom(const Msg& msg) {
        StockImpl* stock = findStock(msg.stockLocate);
        if (!stock) {
            return;
        }
        const Side side = msg.side == 'B' ? Side::Bid : Side::Ask;
        addOrder(*stock, orderRef(msg.orderRefNum), msg.price, msg.quantity, side);
    }

    void reduce(uint16_t netLocate, uint64_t netRef, uint32_t netShares) {
        StockImpl* stock = findStock(netLocate);
        if (!stock) {
            return;
        }
        const Found f = findOrder(netRef);
        if (f.order == NIL) {
            return;
        }

        Order& o = pool_[f.order];
        o.quantity -= static_cast<int32_t>(fromBigEndian(netShares));
        if (o.quantity <= 0) {
            removeOrder(*stock, f);
        }
    }

    [[nodiscard]] static uint32_t orderRef(uint64_t netRef) noexcept {
        const uint64_t v = fromBigEndian(netRef);
        assert(v != 0 && v <= UINT32_MAX); // 0 is DirectMap's empty-slot marker
        return static_cast<uint32_t>(v);
    }

    [[nodiscard]] StockImpl* findStock(uint16_t netLocate) {
        auto& stock = stocks_[fromBigEndian(netLocate)];
        if (!stock) {
            std::cout << "Stock not found\n";
            return nullptr;
        }
        return &*stock;
    }

    struct Found {
        uint32_t order;
        std::size_t slot;
    };

    [[nodiscard]] Found findOrder(uint64_t netRef) const {
        const std::size_t slot = orders_.slotOf(orderRef(netRef));
        if (slot == decltype(orders_)::npos) {
            std::cout << "Order not in map\n";
            return {NIL, slot};
        }
        return {orders_.valueAt(slot), slot};
    }

    void addOrder(StockImpl& stock, uint32_t seq, uint32_t netPrice, uint32_t netQuantity,
                  Side side) {
        const uint32_t i = pool_.alloc();
        pool_[i].init(seq, static_cast<int32_t>(fromBigEndian(netPrice)),
                      static_cast<int32_t>(fromBigEndian(netQuantity)), side);
        stock.addOrder(i);
        liveOrders_++;
        peakLiveOrders_ = std::max(peakLiveOrders_, liveOrders_);
        orders_.insert(seq, i);
    }

    void removeOrder(StockImpl& stock, Found f) {
        stock.removeOrder(f.order);
        liveOrders_--;
        orders_.eraseAt(f.slot);
        pool_.release(f.order);
    }

    OrderPool pool_; // declared first: Stocks refer to it
    std::vector<std::optional<StockImpl>> stocks_;
    DirectMap<uint32_t, uint32_t, 1, HugePageAllocator<std::byte>> orders_;
    std::size_t liveOrders_ = 0;
};

} // namespace ll::itch50
