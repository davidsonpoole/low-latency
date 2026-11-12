#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>

#include "book/PriceLevelBook.h"
#include "generator/FrameWriter.h"
#include "generator/Generator.h"
#include "itch50/Parser.h"

using namespace ll::itch50;

namespace {

constexpr std::size_t SYMBOLS = 200;
constexpr std::size_t MAX_LIVE = 500;
constexpr int MESSAGES = 300'000;

void testSymbols() {
    std::mt19937_64 rng(7);
    const auto symbols = makeSymbols(SYMBOLS, rng);
    assert(symbols.size() == SYMBOLS);

    std::set<std::array<char, 8>> tickers;
    for (const Symbol& s : symbols) {
        tickers.insert(s.ticker);
        assert(s.medianPrice >= PRICE_TICK && s.medianPrice % PRICE_TICK == 0);
        assert(s.medianPrice <= 500 * PRICE_SCALE);
    }
    assert(tickers.size() == SYMBOLS);
}

// Replays a generated session through the real parser. The parser prints a line for
// any message naming an unknown stock or order, so silence means every cancel,
// execution, delete and replace referred to an order that was live.
void testSessionReplaysCleanly() {
    std::mt19937_64 rng(42);
    const auto symbols = makeSymbols(SYMBOLS, rng);
    Generator generator(symbols, {.maxLiveOrders = MAX_LIVE, .priceStddevPercent = 1.0}, rng);

    FrameWriter out;
    generator.writeSessionStart(out);
    std::size_t peakLive = 0;
    for (int i = 0; i < MESSAGES; i++) {
        generator.writeNext(out);
        peakLive = std::max(peakLive, generator.liveOrders());
    }
    assert(peakLive == MAX_LIVE); // reached the cap and never passed it

    Parser<ll::PriceLevelBook> parser(SYMBOLS + 1, 1024);
    std::ostringstream captured;
    std::streambuf* original = std::cout.rdbuf(captured.rdbuf());

    std::map<char, std::size_t> counts;
    const std::byte* data = out.data();
    std::size_t pos = 0;
    while (pos < out.size()) {
        const auto len = static_cast<std::size_t>((std::to_integer<unsigned>(data[pos]) << 8) |
                                                  std::to_integer<unsigned>(data[pos + 1]));
        const std::byte* msg = data + pos + 2;
        const char type = static_cast<char>(msg[0]);
        counts[type]++;
        if (type == 'A') {
            const auto add = loadMsg<AddOrderMsg>(msg + 1);
            assert(fromBigEndian(add.price) % PRICE_TICK == 0);
            assert(fromBigEndian(add.stockLocate) >= 1 && fromBigEndian(add.stockLocate) <= SYMBOLS);
        }
        parser.parse(msg, len);
        pos += 2 + len;
    }
    std::cout.rdbuf(original);

    const std::string log = captured.str();
    assert(log.find("not found") == std::string::npos);
    assert(log.find("not in map") == std::string::npos);
    assert(parser.liveOrders() == generator.liveOrders());

    assert(counts['S'] == 3 && counts['R'] == SYMBOLS);
    for (char type : std::string("AFECXDU")) {
        assert(counts[type] > 0);
    }
}

} // namespace

int main() {
    testSymbols();
    testSessionReplaysCleanly();
    std::cout << "GeneratorTest passed\n";
}
