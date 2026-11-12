#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include "generator/FrameWriter.h"
#include "itch50/Endian.h"
#include "itch50/Messages.h"

namespace ll::itch50 {

// ITCH prices are fixed point with four implied decimal places.
inline constexpr uint32_t PRICE_SCALE = 10000;
inline constexpr uint32_t PRICE_TICK = 100; // $0.01

// Rounds to a whole tick, at least one tick, and small enough that the orderbook's
// int32 prices can hold it.
[[nodiscard]] inline uint32_t roundToTick(double price) {
    constexpr double maxTicks = 21'474'836.0; // INT32_MAX / PRICE_TICK
    const double ticks = std::clamp(std::round(price / PRICE_TICK), 1.0, maxTicks);
    return static_cast<uint32_t>(ticks) * PRICE_TICK;
}

struct Symbol {
    std::array<char, 8> ticker; // left-justified and space-padded, as ITCH sends it
    uint32_t medianPrice;       // in ITCH price units
};

// Unique random tickers of 1-5 letters. Median prices are drawn log-uniformly
// from $1 to $500, so cheap and expensive stocks are both common.
inline std::vector<Symbol> makeSymbols(std::size_t count, std::mt19937_64& rng) {
    std::uniform_int_distribution<int> length(1, 5);
    std::uniform_int_distribution<int> letter('A', 'Z');
    std::uniform_real_distribution<double> logDollars(std::log(1.0), std::log(500.0));

    std::unordered_set<std::string> used;
    std::vector<Symbol> symbols;
    symbols.reserve(count);
    while (symbols.size() < count) {
        std::string name(static_cast<std::size_t>(length(rng)), ' ');
        for (char& c : name) {
            c = static_cast<char>(letter(rng));
        }
        if (!used.insert(name).second) {
            continue;
        }

        Symbol symbol{};
        symbol.ticker.fill(' ');
        std::copy(name.begin(), name.end(), symbol.ticker.begin());
        symbol.medianPrice = roundToTick(std::exp(logDollars(rng)) * PRICE_SCALE);
        symbols.push_back(symbol);
    }
    return symbols;
}

struct GeneratorConfig {
    std::size_t maxLiveOrders = 1'000'000;
    double priceStddevPercent = 1.0; // of each symbol's median
};

// Produces one ITCH session: system events and the stock directory, then an endless
// stream of order messages. Each order message is drawn uniformly from the types that
// are valid right now, and every message that refers to an order refers to a live one.
class Generator {
public:
    Generator(const std::vector<Symbol>& symbols, GeneratorConfig config, std::mt19937_64& rng)
        : symbols_(symbols), config_(config), rng_(rng) {
        if (symbols_.empty() || symbols_.size() > UINT16_MAX) {
            throw std::invalid_argument("symbol count must be in 1..65535");
        }
        if (config_.maxLiveOrders == 0) {
            throw std::invalid_argument("maxLiveOrders must be at least 1");
        }
        live_.reserve(config_.maxLiveOrders);
    }

    void writeSessionStart(FrameWriter& out) {
        timestamp_ = nanosSinceMidnight();
        for (char code : {'O', 'S', 'Q'}) {
            auto msg = header<SystemEventMsg>(0);
            msg.eventCode = code;
            out.append('S', msg);
        }

        for (std::size_t i = 0; i < symbols_.size(); i++) {
            auto msg = header<StockDirectoryMsg>(locateOf(i));
            std::memcpy(msg.stock, symbols_[i].ticker.data(), sizeof(msg.stock));
            msg.marketCategory = 'Q';
            msg.finStatusInd = 'N';
            msg.roundLotSize = toBigEndian(uint32_t{100});
            msg.roundLotsOnly = 'N';
            msg.issueClass = 'C';
            std::memcpy(msg.issueSubtype, "Z ", sizeof(msg.issueSubtype));
            msg.authenticity = 'P';
            msg.shortSaleThresholdInd = 'N';
            msg.ipoFlag = 'N';
            msg.luldRefPriceTier = '1';
            msg.etpFlag = 'N';
            msg.etpLeverageFactor = 0;
            msg.inverseIndicator = 'N';
            out.append('R', msg);
        }
    }

    void writeNext(FrameWriter& out) {
        // Ordered so the valid choices are always one contiguous range.
        static constexpr std::array<char, 7> TYPES{'A', 'F', 'E', 'C', 'X', 'D', 'U'};
        const std::size_t first = live_.size() < config_.maxLiveOrders ? 0 : 2; // adds need room
        const std::size_t last = live_.empty() ? 1 : TYPES.size() - 1;         // the rest need an order

        timestamp_ = nanosSinceMidnight();
        switch (TYPES[uniform(first, last)]) {
        case 'A': add(out, false); break;
        case 'F': add(out, true); break;
        case 'E': execute(out, false); break;
        case 'C': execute(out, true); break;
        case 'X': cancel(out); break;
        case 'D': deleteOrder(out, pickLive()); break;
        case 'U': replace(out); break;
        default: break;
        }
    }

    [[nodiscard]] std::size_t liveOrders() const noexcept { return live_.size(); }

private:
    struct LiveOrder {
        uint64_t ref;
        uint32_t shares;
        uint16_t locate;
        char side;
    };

    void add(FrameWriter& out, bool attributed) {
        const std::size_t symbol = uniform<std::size_t>(0, symbols_.size() - 1);
        const LiveOrder order{nextRef_++, randomShares(), locateOf(symbol),
                              uniform(0, 1) == 0 ? 'B' : 'S'};
        live_.push_back(order);

        if (attributed) {
            auto msg = header<AddOrderAttrMsg>(order.locate);
            fillAdd(msg, order, symbol);
            std::memcpy(msg.attribution, "GNRT", sizeof(msg.attribution));
            out.append('F', msg);
        } else {
            auto msg = header<AddOrderMsg>(order.locate);
            fillAdd(msg, order, symbol);
            out.append('A', msg);
        }
    }

    template <typename Msg>
    void fillAdd(Msg& msg, const LiveOrder& order, std::size_t symbol) {
        msg.orderRefNum = toBigEndian(order.ref);
        msg.side = order.side;
        msg.quantity = toBigEndian(order.shares);
        std::memcpy(msg.stock, symbols_[symbol].ticker.data(), sizeof(msg.stock));
        msg.price = toBigEndian(drawPrice(symbol));
    }

    // Executions may fill the whole order, which removes it.
    void execute(FrameWriter& out, bool withPrice) {
        const std::size_t i = pickLive();
        LiveOrder& order = live_[i];
        const uint32_t shares = uniform<uint32_t>(1, order.shares);

        if (withPrice) {
            auto msg = header<OrderExecutedWithPriceMsg>(order.locate);
            msg.orderRefNum = toBigEndian(order.ref);
            msg.executedShares = toBigEndian(shares);
            msg.matchNum = toBigEndian(nextMatch_++);
            msg.printable = 'Y';
            msg.execPrice = toBigEndian(drawPrice(symbolOf(order)));
            out.append('C', msg);
        } else {
            auto msg = header<OrderExecutedMsg>(order.locate);
            msg.orderRefNum = toBigEndian(order.ref);
            msg.executedShares = toBigEndian(shares);
            msg.matchNum = toBigEndian(nextMatch_++);
            out.append('E', msg);
        }

        order.shares -= shares;
        if (order.shares == 0) {
            eraseLive(i);
        }
    }

    // ITCH uses Order Cancel only for partial cancels; cancelling everything is a Delete.
    void cancel(FrameWriter& out) {
        const std::size_t i = pickLive();
        LiveOrder& order = live_[i];
        if (order.shares < 2) {
            deleteOrder(out, i);
            return;
        }

        const uint32_t shares = uniform<uint32_t>(1, order.shares - 1);
        auto msg = header<OrderCancelMsg>(order.locate);
        msg.orderRefNum = toBigEndian(order.ref);
        msg.cancelledShares = toBigEndian(shares);
        out.append('X', msg);
        order.shares -= shares;
    }

    void deleteOrder(FrameWriter& out, std::size_t i) {
        auto msg = header<OrderDeleteMsg>(live_[i].locate);
        msg.orderRefNum = toBigEndian(live_[i].ref);
        out.append('D', msg);
        eraseLive(i);
    }

    // Same symbol and side, new reference number, price and size.
    void replace(FrameWriter& out) {
        LiveOrder& order = live_[pickLive()];
        auto msg = header<OrderReplaceMsg>(order.locate);
        msg.origOrderRefNum = toBigEndian(order.ref);

        order.ref = nextRef_++;
        order.shares = randomShares();
        msg.newOrderRefNum = toBigEndian(order.ref);
        msg.quantity = toBigEndian(order.shares);
        msg.price = toBigEndian(drawPrice(symbolOf(order)));
        out.append('U', msg);
    }

    template <typename Msg>
    [[nodiscard]] Msg header(uint16_t locate) const {
        Msg msg{};
        msg.stockLocate = toBigEndian(locate);
        msg.trackingNum = 0;
        for (int i = 0; i < 6; i++) { // 48-bit big-endian nanoseconds since midnight
            msg.timestamp[i] = static_cast<char>((timestamp_ >> (40 - 8 * i)) & 0xFF);
        }
        return msg;
    }

    [[nodiscard]] uint32_t drawPrice(std::size_t symbol) {
        const double median = symbols_[symbol].medianPrice;
        return roundToTick(median * (1.0 + config_.priceStddevPercent / 100.0 * normal_(rng_)));
    }

    [[nodiscard]] uint32_t randomShares() { return 100 * uniform<uint32_t>(1, 10); }

    [[nodiscard]] std::size_t pickLive() { return uniform<std::size_t>(0, live_.size() - 1); }

    // Order of live_ doesn't matter, so remove by swapping with the last entry.
    void eraseLive(std::size_t i) {
        live_[i] = live_.back();
        live_.pop_back();
    }

    template <typename T>
    [[nodiscard]] T uniform(T low, T high) {
        return std::uniform_int_distribution<T>(low, high)(rng_);
    }

    [[nodiscard]] static uint16_t locateOf(std::size_t symbol) {
        return static_cast<uint16_t>(symbol + 1); // locate 0 is reserved for system messages
    }

    [[nodiscard]] static std::size_t symbolOf(const LiveOrder& order) {
        return static_cast<std::size_t>(order.locate) - 1;
    }

    [[nodiscard]] static uint64_t nanosSinceMidnight() {
        using namespace std::chrono;
        const auto sinceEpoch = duration_cast<nanoseconds>(system_clock::now().time_since_epoch());
        return static_cast<uint64_t>((sinceEpoch % days{1}).count());
    }

    const std::vector<Symbol>& symbols_;
    GeneratorConfig config_;
    std::mt19937_64& rng_;
    std::normal_distribution<double> normal_{0.0, 1.0};
    std::vector<LiveOrder> live_;
    uint64_t nextRef_ = 1; // 0 is never a valid reference number
    uint64_t nextMatch_ = 1;
    uint64_t timestamp_ = 0;
};

} // namespace ll::itch50
