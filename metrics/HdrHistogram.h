#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace ll {

// *Disclaimer* Vibe coded

// High Dynamic Range histogram: fixed relative precision across a huge value range,
// using the same bucket layout as HdrHistogram. Each bucket doubles the width of the
// one before it while keeping the same number of sub-buckets, so a value is always
// stored within 10^-significantDigits of its true size.
//
// All memory is allocated in the constructor; record() is a few instructions and an
// increment. Values above highestTrackable are counted in the top bucket, while max()
// still reports the true value.
class HdrHistogram {
public:
    HdrHistogram(uint64_t highestTrackable, int significantDigits) {
        if (significantDigits < 1 || significantDigits > 5) {
            throw std::invalid_argument("significantDigits must be in 1..5");
        }
        if (highestTrackable < 2) {
            throw std::invalid_argument("highestTrackable must be at least 2");
        }

        uint64_t largestSingleUnitResolution = 2;
        for (int d = 0; d < significantDigits; d++) {
            largestSingleUnitResolution *= 10;
        }
        const int subBucketBits = std::bit_width(largestSingleUnitResolution - 1);

        halfBits_ = subBucketBits - 1;
        halfCount_ = uint64_t{1} << halfBits_;
        subBucketMask_ = (uint64_t{1} << subBucketBits) - 1;

        std::size_t bucketCount = 1;
        for (uint64_t limit = uint64_t{1} << subBucketBits; limit <= highestTrackable; limit <<= 1) {
            bucketCount++;
            if (limit > std::numeric_limits<uint64_t>::max() / 2) {
                break;
            }
        }

        counts_.resize((bucketCount + 1) * halfCount_);
        highestTrackable_ = highestTrackable;
    }

    void record(uint64_t value) noexcept {
        counts_[indexOf(std::min(value, highestTrackable_))]++;
        total_++;
        sum_ += value;
        min_ = std::min(min_, value);
        max_ = std::max(max_, value);
    }

    [[nodiscard]] uint64_t totalCount() const noexcept { return total_; }
    [[nodiscard]] uint64_t min() const noexcept { return total_ ? min_ : 0; }
    [[nodiscard]] uint64_t max() const noexcept { return max_; }

    [[nodiscard]] double mean() const noexcept {
        return total_ ? static_cast<double>(sum_) / static_cast<double>(total_) : 0.0;
    }

    // The smallest recorded value (to within bucket precision) that at least
    // `percentile` percent of samples are less than or equal to.
    [[nodiscard]] uint64_t valueAtPercentile(double percentile) const noexcept {
        if (total_ == 0) {
            return 0;
        }

        const double fraction = std::clamp(percentile, 0.0, 100.0) / 100.0;
        const auto rank = static_cast<uint64_t>(fraction * static_cast<double>(total_) + 0.5);
        const uint64_t target = std::max<uint64_t>(rank, 1);

        uint64_t cumulative = 0;
        for (std::size_t i = 0; i < counts_.size(); i++) {
            cumulative += counts_[i];
            if (cumulative >= target) {
                return std::min(highestEquivalent(i), max_);
            }
        }
        return max_;
    }

private:
    [[nodiscard]] std::size_t indexOf(uint64_t value) const noexcept {
        // The OR pins small values into bucket 0, which covers the full sub-bucket range.
        const int bucket = std::bit_width(value | subBucketMask_) - halfBits_ - 1;
        const uint64_t subBucket = value >> bucket;
        return (static_cast<std::size_t>(bucket + 1) << halfBits_) + subBucket - halfCount_;
    }

    [[nodiscard]] uint64_t highestEquivalent(std::size_t index) const noexcept {
        int bucket = static_cast<int>(index >> halfBits_) - 1;
        uint64_t subBucket = (index & (halfCount_ - 1)) + halfCount_;
        if (bucket < 0) {
            subBucket -= halfCount_;
            bucket = 0;
        }
        return (subBucket << bucket) + (uint64_t{1} << bucket) - 1;
    }

    std::vector<uint64_t> counts_;
    int halfBits_ = 0;
    uint64_t halfCount_ = 0;
    uint64_t subBucketMask_ = 0;
    uint64_t highestTrackable_ = 0;
    uint64_t total_ = 0;
    uint64_t sum_ = 0;
    uint64_t min_ = std::numeric_limits<uint64_t>::max();
    uint64_t max_ = 0;
};

} // namespace ll
