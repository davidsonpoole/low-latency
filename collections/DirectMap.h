#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "collections/Nil.h"

namespace ll {

// Open-addressed map from a nonzero integer key to a uint32_t value. Keys are placed
// by Fibonacci hashing with linear probing, and 0 marks an empty slot.
template <typename K>
class DirectMap {
public:
    // capacity must be a power of two, at least 2 (with 1, hash() would shift by 64).
    explicit DirectMap(std::size_t capacity)
        : slots_(capacity), capacity_(capacity), mask_(capacity - 1),
        shift_(64 - std::countr_zero(capacity)) {
        if (!std::has_single_bit(capacity) || capacity < 2) {
            throw std::invalid_argument("DirectMap capacity must be a power of two, at least 2");
        }
    }

    [[nodiscard]] uint32_t find(K key) const {
        std::size_t idx = probe(key);
        return slots_[idx].key == key ? slots_[idx].value : NIL;
    }

    void insert(K key, uint32_t value) {
        std::size_t idx = probe(key);

        if (slots_[idx].key && slots_[idx].key == key) {
            // already present
            return;
        }
        if (slots_[idx].key) {
            throw std::runtime_error("DirectMap at capacity");
        }

        slots_[idx] = {key, value};
    }

    void erase(K key) {
        std::size_t idx = probe(key);

        if (!slots_[idx].key || slots_[idx].key != key) {
            throw std::runtime_error("DirectMap key doesn't exist");
        }

        slots_[idx] = Entry{};

        // Backward-shift deletion: pull later entries into the hole so probes stay unbroken.
        std::size_t hole = idx;
        for (std::size_t i = (idx + 1) & mask_; slots_[i].key && i != idx; i = (i + 1) & mask_) {
            std::size_t home = hash(slots_[i].key);

            if (((i - home) & mask_) >= ((i - hole) & mask_)) {
                slots_[hole] = slots_[i];
                slots_[i] = Entry{};
                hole = i;
            }
        }
    }

    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

private:
    struct Entry {
        K key = 0;
        uint32_t value = NIL;
    };

    // Fibonacci hashing: 2^64 / golden ratio, rounded to odd. The top log2(capacity) bits
    // of the product are the slot.
    [[nodiscard]] std::size_t hash(K key) const noexcept {
        constexpr uint64_t GOLDEN = 0x9E3779B97F4A7C15ULL;
        return (static_cast<uint64_t>(key) * GOLDEN) >> shift_;
    }

    [[nodiscard]] std::size_t probe(K key) const {
        std::size_t i = hash(key);
        std::size_t steps = 0;
        while (slots_[i].key && slots_[i].key != key && steps != capacity_) {
            i = (i + 1) & mask_;
            steps++;
        }
        return i;
    }

    std::vector<Entry> slots_;
    std::size_t capacity_;
    std::size_t mask_;
    unsigned shift_;
};

} // namespace ll
