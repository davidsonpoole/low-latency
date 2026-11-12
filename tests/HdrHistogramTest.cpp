#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
#include <algorithm>

#include "metrics/HdrHistogram.h"

using ll::HdrHistogram;

namespace {

void testEmpty() {
    HdrHistogram h(1'000'000, 3);
    assert(h.totalCount() == 0 && h.min() == 0 && h.max() == 0);
    assert(h.valueAtPercentile(50.0) == 0);
}

// Below the first bucket's limit every integer has its own counter.
void testSmallValuesAreExact() {
    HdrHistogram h(1'000'000, 3);
    for (uint64_t v = 1; v <= 1000; v++) {
        h.record(v);
    }
    assert(h.totalCount() == 1000 && h.min() == 1 && h.max() == 1000);
    assert(h.valueAtPercentile(50.0) == 500);
    assert(h.valueAtPercentile(99.0) == 990);
    assert(h.valueAtPercentile(100.0) == 1000);
    assert(h.mean() == 500.5);
}

// Compare against exact sorted percentiles across many orders of magnitude.
void testRelativeErrorMatchesPrecision() {
    HdrHistogram h(uint64_t{1} << 40, 3);
    std::mt19937_64 rng(12345);
    std::lognormal_distribution<double> dist(9.0, 3.0);

    std::vector<uint64_t> samples;
    for (int i = 0; i < 200000; i++) {
        const auto v = std::clamp<uint64_t>(static_cast<uint64_t>(dist(rng)), 1, uint64_t{1} << 39);
        samples.push_back(v);
        h.record(v);
    }
    std::sort(samples.begin(), samples.end());

    for (double p : {1.0, 25.0, 50.0, 90.0, 99.0, 99.9, 99.99}) {
        const auto rank = static_cast<std::size_t>(p / 100.0 * 200000.0 + 0.5);
        const auto exact = static_cast<double>(samples[rank - 1]);
        const auto reported = static_cast<double>(h.valueAtPercentile(p));
        assert(std::abs(reported - exact) / exact <= 0.001);
    }
}

void testValuesAboveRangeAreClampedButMaxIsTrue() {
    HdrHistogram h(10'000, 3);
    h.record(5);
    h.record(1'000'000);
    assert(h.totalCount() == 2);
    assert(h.max() == 1'000'000);
    assert(h.valueAtPercentile(100.0) >= 10'000);
}

} // namespace

int main() {
    testEmpty();
    testSmallValuesAreExact();
    testRelativeErrorMatchesPrecision();
    testValuesAboveRangeAreClampedButMaxIsTrue();
    std::cout << "HdrHistogramTest passed\n";
}
