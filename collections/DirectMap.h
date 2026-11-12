#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "collections/Nil.h"

namespace ll {

static long probes_ = 0;

// Open-addressed map from a nonzero integer key to a uint32_t value. Keys index
// the table directly (no hash), and 0 marks an empty slot.
template <typename K>
class DirectMap {
public:
    // capacity must be a power of two.
    explicit DirectMap(std::size_t capacity)
        : slots_(capacity), capacity_(capacity), mask_(capacity - 1) {
        if (!std::has_single_bit(capacity)) {
            throw std::invalid_argument("DirectMap capacity must be a power of two");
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
            std::size_t home = slots_[i].key & mask_;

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

    [[nodiscard]] std::size_t probe(K key) const {
        std::size_t i = key;
        std::size_t steps = 0;
        while (slots_[i & mask_].key && slots_[i & mask_].key != key && steps != capacity_) {
            i++;
            steps++;
            probes_++;
        }
        return i & mask_;
    }

    std::vector<Entry> slots_;
    std::size_t capacity_;
    std::size_t mask_;
};

} // namespace ll
