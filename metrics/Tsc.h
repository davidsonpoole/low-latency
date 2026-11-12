#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>

#include <x86intrin.h>

namespace ll {

// Fenced timestamp reads, so the measured code can't be reordered out of the interval.
[[nodiscard]] inline uint64_t tscStart() noexcept {
    _mm_lfence();
    uint64_t t = __rdtsc();
    _mm_lfence();
    return t;
}

[[nodiscard]] inline uint64_t tscEnd() noexcept {
    uint32_t cpuid;
    uint64_t t = __rdtscp(&cpuid);
    _mm_lfence();
    return t;
}

// Smallest observed cost of an empty tscStart()/tscEnd() pair, in ticks. Every
// measured interval includes roughly this much timer cost.
[[nodiscard]] inline uint64_t measureTscOverhead(int iterations = 100000) noexcept {
    uint64_t best = std::numeric_limits<uint64_t>::max();
    for (int i = 0; i < iterations; i++) {
        const uint64_t start = tscStart();
        best = std::min(best, tscEnd() - start);
    }
    return best;
}

// Measures the TSC rate against the wall clock between construction and each query.
// Accurate over a long run, and costs nothing while the run is in progress.
class TscStopwatch {
public:
    TscStopwatch() : wallStart_(Clock::now()), tscStart_(tscStart()) {}

    [[nodiscard]] double elapsedSeconds() const {
        return std::chrono::duration<double>(Clock::now() - wallStart_).count();
    }

    [[nodiscard]] double ticksPerNanosecond() const {
        const uint64_t ticks = tscEnd() - tscStart_;
        return static_cast<double>(ticks) / (elapsedSeconds() * 1e9);
    }

private:
    using Clock = std::chrono::steady_clock;

    Clock::time_point wallStart_;
    uint64_t tscStart_;
};

} // namespace ll
