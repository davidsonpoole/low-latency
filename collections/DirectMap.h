#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>
#include <cassert>

namespace ll {

// Open-addressed map from a nonzero integer key to a value of type V. Keys are placed
// by Fibonacci hashing with linear probing, and 0 marks an empty slot.
template <typename K, typename V, unsigned MaxLoadShift = 1, typename Alloc = std::allocator<std::byte>>
class DirectMap {
public:
    static_assert(MaxLoadShift >= 1, "linear probing needs at least half the slots empty");

    // capacity must be a power of two, at least 2 (with 1, hash() would shift by 64).
    explicit DirectMap(std::size_t capacity)
        : slots_(capacity), capacity_(capacity), mask_(capacity - 1),
        shift_(64 - std::countr_zero(capacity)) {
        if (!std::has_single_bit(capacity) || capacity < 2) {
            throw std::invalid_argument("DirectMap capacity must be a power of two, at least 2");
        }
    }

    V& findOrInsert(K key) {
        assert(key != 0);
        std::size_t idx = probe(key);
        if (slots_[idx].key != key) {
            if (needsGrowth()) {
                grow();
                idx = probe(key);
            }
            assert(slots_[idx].key == 0);
            slots_[idx] = {key, V{}};
            ++size_;
        }
        return slots_[idx].value;
    }

    [[nodiscard]] V* find(K key) {
        std::size_t idx = probe(key);
        return slots_[idx].key == key ? &slots_[idx].value : nullptr;
    }

    [[nodiscard]] const V* find(K key) const {
        std::size_t idx = probe(key);
        return slots_[idx].key == key ? &slots_[idx].value : nullptr;
    }

    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    // Slot holding key, or npos. Valid only until the next insert, erase or grow
    [[nodiscard]] std::size_t slotOf(K key) const {
        const std::size_t idx = probe(key);
        return slots_[idx].key ? idx : npos;
    }

    [[nodiscard]] V& valueAt(std::size_t slot) {
        return slots_[slot].value;
    }

    [[nodiscard]] const V& valueAt(std::size_t slot) const {
        return slots_[slot].value;
    }

    void insert(K key, const V& value) {
        assert(key != 0);
        std::size_t idx = probe(key);

        if (slots_[idx].key == key) {
            // already present
            return;
        }
        if (needsGrowth()) {
            grow();
            idx = probe(key);
        }
        assert(slots_[idx].key == 0);
        slots_[idx] = {key, value};
        ++size_;
    }

    void erase(K key) {
        assert(key != 0);
        const std::size_t slot = slotOf(key);

        if (slot == npos) {
            throw std::runtime_error("DirectMap key doesn't exist");
        }
        eraseAt(slot);
    }

    void eraseAt(std::size_t slot) {
        assert(slot < capacity_ && slots_[slot].key != 0);
        slots_[slot] = Entry{};

        // Backward-shift deletion: pull later entries into the hole so probes stay unbroken.
        std::size_t hole = slot;
        for (std::size_t i = (slot + 1) & mask_; slots_[i].key; i = (i + 1) & mask_) {
            std::size_t home = hash(slots_[i].key);

            if (((i - home) & mask_) >= ((i - hole) & mask_)) {
                slots_[hole] = slots_[i];
                slots_[i] = Entry{};
                hole = i;
            }
        }
        --size_;
    }

    // Cache hints. Neither changes the map. prefetch pulls in key's home slot, where
    // key sits unless it collided. homeValue reads that slot's value whether or not it
    // holds key (an empty slot's value is V{}), so it is a guess, only good for
    // choosing what to prefetch next. Any key is allowed, including 0.
    void prefetch(K key) const noexcept { __builtin_prefetch(&slots_[hash(key)]); }
    [[nodiscard]] const V& homeValue(K key) const noexcept { return slots_[hash(key)].value; }

    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

private:
    struct Entry {
        K key = 0;
        V value{};
    };

    // True if one more entry would push the table past its maximum load.
    [[nodiscard]] bool needsGrowth() const noexcept {
        return ((size_ + 1) << MaxLoadShift) > capacity_;
    }

    // Fibonacci hashing: 2^64 / golden ratio, rounded to odd. The top log2(capacity) bits
    // of the product are the slot.
    [[nodiscard]] std::size_t hash(K key) const noexcept {
        constexpr uint64_t GOLDEN = 0x9E3779B97F4A7C15ULL;
        return (static_cast<uint64_t>(key) * GOLDEN) >> shift_;
    }

    [[nodiscard]] std::size_t probe(K key) const {
        std::size_t i = hash(key);
        while (slots_[i].key && slots_[i].key != key) {
            i = (i + 1) & mask_;
        }
        return i;
    }

    // private method puts an entry that is not present into the table that has room
    void place(K key, const V& value) {
        std::size_t i = hash(key);
        while (slots_[i].key) {
            i = (i + 1) & mask_;
        }
        slots_[i] = {key, value};
        ++size_;
    }

    void grow() {
        Slots old = std::move(slots_);
        slots_ = Slots(capacity_ * 2);
        capacity_ *= 2;
        mask_ = capacity_ - 1;
        shift_ = 64 - std::countr_zero(capacity_);
        size_ = 0;

        for (const Entry& e : old) {
            if (e.key != 0) {
                place(e.key, e.value);
            }
        }
    }

    using Slots = std::vector<Entry, typename std::allocator_traits<Alloc>::template rebind_alloc<Entry>>;
    Slots slots_;
    std::size_t capacity_;
    std::size_t size_ = 0;
    std::size_t mask_;
    unsigned shift_;
};

} // namespace ll
