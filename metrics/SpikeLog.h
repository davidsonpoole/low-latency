#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <ostream>
#include <vector>

#include "metrics/Tsc.h"

namespace ll {

// Remembers the samples slower than a threshold so they can be lined up with a kernel trace
// (perf record -k CLOCK_MONOTONIC). The hot path stores only TSC values; they are converted to
// CLOCK_MONOTONIC when written, using a TSC/monotonic pair taken at construction and the TSC
// rate measured over the run.
//
// All memory is allocated up front, and record() is one compare when the sample is fast.
// Spikes beyond the capacity are counted but not stored.
class SpikeLog {
public:
    struct Spike {
        uint64_t startTsc;
        uint64_t ticks;
        uint64_t index;    // message number, from 0
        char type;         // ITCH message type
        uint16_t locate;   // stock locate (host order)
    };

    SpikeLog(uint64_t thresholdTicks, std::size_t capacity) : thresholdTicks_(thresholdTicks) {
        spikes_.reserve(capacity);
        timespec ts{};
        clock_gettime(CLOCK_MONOTONIC, &ts);
        tsc0_ = tscStart();
        mono0Ns_ = static_cast<uint64_t>(ts.tv_sec) * 1'000'000'000 + static_cast<uint64_t>(ts.tv_nsec);
    }

    void record(uint64_t startTsc, uint64_t ticks, uint64_t index, const std::byte* msg) noexcept {
        if (ticks < thresholdTicks_) [[likely]] return;
        if (spikes_.size() == spikes_.capacity()) {
            dropped_++;
            return;
        }
        const auto locate = static_cast<uint16_t>((static_cast<unsigned>(msg[1]) << 8) | static_cast<unsigned>(msg[2]));
        spikes_.push_back({startTsc, ticks, index, static_cast<char>(msg[0]), locate});
    }

    [[nodiscard]] std::size_t size() const noexcept { return spikes_.size(); }
    [[nodiscard]] uint64_t dropped() const noexcept { return dropped_; }

    // CSV: start and end as CLOCK_MONOTONIC seconds (perf script's time format), duration in ns.
    void write(std::ostream& out, double ticksPerNs) const {
        out << "start_s,end_s,duration_ns,index,type,locate\n";
        char line[128];
        for (const Spike& s : spikes_) {
            const double startNs = static_cast<double>(mono0Ns_) +
                                   static_cast<double>(static_cast<int64_t>(s.startTsc - tsc0_)) / ticksPerNs;
            const double durNs = static_cast<double>(s.ticks) / ticksPerNs;
            std::snprintf(line, sizeof line, "%.9f,%.9f,%.1f,%llu,%c,%u\n", startNs / 1e9,
                          (startNs + durNs) / 1e9, durNs, static_cast<unsigned long long>(s.index),
                          s.type, static_cast<unsigned>(s.locate));
            out << line;
        }
    }

private:
    uint64_t thresholdTicks_;
    std::vector<Spike> spikes_;
    uint64_t dropped_ = 0;
    uint64_t tsc0_ = 0;
    uint64_t mono0Ns_ = 0;
};

} // namespace ll
