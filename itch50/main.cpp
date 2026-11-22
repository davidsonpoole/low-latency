#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <limits>
#include <iomanip>
#include <iostream>
#include <span>
#include <string>

#include "book/OrderBook.h"
#include "book/PriceLevelBook.h"
#include "book/SortedOrderBook.h"
#include "book/UnsortedOrderBook.h"
#include "itch50/Parser.h"
#include "metrics/HdrHistogram.h"
#include "metrics/SpikeLog.h"
#include "metrics/Tsc.h"
#include "mux/Multiplexor.h"
#include "reader/BinaryFileReader.h"
#include "reader/BinarySocketReader.h"
#include "reader/Reader.h"

namespace {

constexpr const char* DEFAULT_FILE = "data/12302019.NASDAQ_ITCH50";
constexpr std::size_t MAX_STOCKS = 10000;
constexpr uint32_t MAX_LIVE_ORDERS = 4u * 1024 * 1024;
constexpr uint64_t HIGHEST_TRACKABLE_TICKS = uint64_t{1} << 37; // tens of seconds
constexpr int SIGNIFICANT_DIGITS = 3;
constexpr double DEFAULT_SPIKE_NS = 20'000;
constexpr std::size_t MAX_SPIKES = 1 << 16;

struct SpikeOptions {
    std::string path;                    // empty: spike logging off
    double thresholdNs = DEFAULT_SPIKE_NS;
};

// Rough TSC rate from a short busy wait, only to turn the spike threshold into ticks before
// the run. The rate printed and used for the CSV is measured over the whole run.
double quickTicksPerNs() {
    const ll::TscStopwatch sw;
    while (sw.elapsedSeconds() < 0.02) {
    }
    return sw.ticksPerNanosecond();
}

void printLatency(const ll::HdrHistogram& latency, double ticksPerNs) {
    const auto row = [&](const char* label, double ticks) {
        std::cout << "  " << std::left << std::setw(9) << label << std::right << std::setw(14)
                  << ticks / ticksPerNs << '\n';
    };
    const auto percentile = [&](const char* label, double p) {
        row(label, static_cast<double>(latency.valueAtPercentile(p)));
    };

    std::cout << "latency per message (ns):\n" << std::fixed << std::setprecision(1);
    row("min", static_cast<double>(latency.min()));
    row("mean", latency.mean());
    percentile("p50", 50.0);
    percentile("p90", 90.0);
    percentile("p99", 99.0);
    percentile("p99.9", 99.9);
    percentile("p99.99", 99.99);
    percentile("p99.999", 99.999);
    row("max", static_cast<double>(latency.max()));
}

// Instantiated once per book type, so each book's calls inline into its own message loop.
template <ll::OrderBook Book, template <typename> class ReaderT>
int run(const std::string& path, const SpikeOptions& spikeOpts) {

    // lock memory
    if (mlockall(MCL_CURRENT | MCL_FUTURE) > 0) {
        std::cerr << "Unable to lock memory. Error: " << errno << '\n';
    }

    ll::itch50::Parser<Book> parser(MAX_STOCKS, MAX_LIVE_ORDERS);
    ll::HdrHistogram latency(HIGHEST_TRACKABLE_TICKS, SIGNIFICANT_DIGITS);
    // With logging off the threshold is unreachable, so the loop runs the same compare either way.
    const uint64_t spikeTicks = spikeOpts.path.empty()
        ? std::numeric_limits<uint64_t>::max()
        : static_cast<uint64_t>(spikeOpts.thresholdNs * quickTicksPerNs());
    ll::SpikeLog spikes(spikeTicks, spikeOpts.path.empty() ? 0 : MAX_SPIKES);

    // Prefetching for upcoming messages happens inside the timed region: it's work done
    // on this message's clock.
    auto onMessage = [&](const std::byte* msg, std::size_t len, std::span<const std::byte> ahead) {
        const uint64_t start = ll::tscStart();
        parser.parse(msg, len, ahead);
        const uint64_t ticks = ll::tscEnd() - start;
        spikes.record(start, ticks, latency.totalCount(), msg);
        latency.record(ticks);
    };

    using ReaderImpl = ReaderT<decltype(onMessage)>;
    static_assert(ll::Reader<ReaderImpl, decltype(onMessage)>);
    ReaderImpl reader(path, onMessage);
    ll::Multiplexor mux(reader);

    const uint64_t timerOverhead = ll::measureTscOverhead();
    const ll::TscStopwatch stopwatch;
    mux.run();
    const double seconds = stopwatch.elapsedSeconds();
    const double ticksPerNs = stopwatch.ticksPerNanosecond();

    std::cout << "messages:     " << latency.totalCount() << '\n'
              << "live orders:  " << parser.liveOrders() << '\n'
              << std::fixed << std::setprecision(2) << "elapsed:      " << seconds << " s ("
              << static_cast<double>(latency.totalCount()) / seconds / 1e6 << " M msgs/s)\n"
              << "tsc rate:     " << ticksPerNs << " GHz\n"
              << std::setprecision(1) << "timer cost:   "
              << static_cast<double>(timerOverhead) / ticksPerNs
              << " ns (included in every sample below)\n";
    printLatency(latency, ticksPerNs);
    std::cout << "Peak live orders: " << parser.peakLiveOrders_ << '\n';
    std::cout << "Peak live levels: " << ll::peakLiveLevels << '\n';
    if (!spikeOpts.path.empty()) {
        std::ofstream out(spikeOpts.path);
        spikes.write(out, ticksPerNs);
        std::cout << "spikes:       " << spikes.size() << " over " << spikeOpts.thresholdNs
                  << " ns written to " << spikeOpts.path;
        if (spikes.dropped()) std::cout << " (" << spikes.dropped() << " more not stored)";
        std::cout << '\n';
    }
    return 0;
}

int usage(const char* program) {
    std::cerr << "usage: " << program
              << " [--book price-level|sorted|unsorted] [--reader file|socket] [--spikes csv [--spike-ns n]] [file]\n"
              << "  --book  order book implementation (default: price-level)\n"
              << "  --reader  reader implementation (default: file)\n"
              << "  --spikes  write messages slower than --spike-ns (default 20000) to csv, with\n"
              << "            CLOCK_MONOTONIC times to match against perf record -k CLOCK_MONOTONIC\n"
              << "  file    ITCH 5.0 file (default: " << DEFAULT_FILE << ")\n";
    return 2;
}

} // namespace

template <template <typename> class ReaderT>
int runWithBook(const std::string& book, const std::string& path, const SpikeOptions& spikes,
                const char* program) {
    if (book == "price-level") return run<ll::PriceLevelBook, ReaderT>(path, spikes);
    if (book == "sorted") return run<ll::SortedOrderBook, ReaderT>(path, spikes);
    if (book == "unsorted") return run<ll::UnsortedOrderBook, ReaderT>(path, spikes);
    return usage(program);
}

int main(int argc, char** argv) {
    std::string book = "price-level";
    std::string reader = "file";
    std::string path = DEFAULT_FILE;
    bool pathGiven = false;
    SpikeOptions spikes;

    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--book" && i + 1 < argc) {
            book = argv[++i];
        } else if (arg == "--reader" && i + 1 < argc) {
            reader = argv[++i];
        } else if (arg == "--spikes" && i + 1 < argc) {
            spikes.path = argv[++i];
        } else if (arg == "--spike-ns" && i + 1 < argc) {
            spikes.thresholdNs = std::stod(argv[++i]);
        } else if (arg.starts_with("-") || pathGiven) {
            return usage(argv[0]);
        } else {
            path = arg;
            pathGiven = true;
        }
    }

    try {
        if (reader == "file") return runWithBook<ll::BinaryFileReader>(book, path, spikes, argv[0]);
        if (reader == "socket") return runWithBook<ll::BinarySocketReader>(book, path, spikes, argv[0]);
        return usage(argv[0]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
