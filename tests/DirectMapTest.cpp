#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <unordered_map>

#include "collections/DirectMap.h"

using ll::DirectMap;

namespace {

template <typename Fn>
bool throws(Fn fn) {
    try {
        fn();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

void testInsertFindErase() {
    DirectMap<uint64_t, uint32_t> m(4);
    assert(m.capacity() == 4);
    assert(m.empty());
    assert(m.find(3) == nullptr);

    m.insert(3, 30);
    m.insert(3, 99); // already present: keeps the original value
    assert(!m.empty());
    assert(m.find(3) && *m.find(3) == 30);

    *m.find(3) = 31; // find returns a pointer into the table, so writes stick
    assert(*m.find(3) == 31);

    m.erase(3);
    assert(m.find(3) == nullptr);
    assert(m.empty());
    assert(throws([&] { m.erase(3); }));
}

void testConstFind() {
    DirectMap<uint64_t, uint32_t> m(4);
    m.insert(5, 50);
    const auto& view = m;
    const uint32_t* p = view.find(5); // the const overload returns const V*
    assert(p && *p == 50);
    assert(view.find(6) == nullptr);
}

struct Level {
    uint32_t head = 0xFFFFFFFF;
    uint32_t tail = 0xFFFFFFFF;
};

void testFindOrInsert() {
    DirectMap<int32_t, Level> m(4);

    Level& created = m.findOrInsert(1000); // new key: default-constructed value
    assert(created.head == 0xFFFFFFFF && created.tail == 0xFFFFFFFF);
    created.head = 1;
    created.tail = 2;

    Level& again = m.findOrInsert(1000); // existing key: same value, nothing added
    assert(again.head == 1 && again.tail == 2);

    m.erase(1000);
    assert(m.empty());
}

void testGrowsAndKeepsEveryEntry() {
    DirectMap<uint64_t, uint32_t> m(2);
    constexpr uint32_t COUNT = 1000;
    for (uint32_t k = 1; k <= COUNT; k++) {
        m.insert(k, k * 10);
    }
    assert(m.capacity() >= 2 * COUNT); // load never goes above half
    for (uint32_t k = 1; k <= COUNT; k++) {
        assert(m.find(k) && *m.find(k) == k * 10);
    }

    for (uint32_t k = 1; k <= COUNT; k += 2) {
        m.erase(k);
    }
    for (uint32_t k = 1; k <= COUNT; k++) {
        const uint32_t* v = m.find(k);
        assert(k % 2 == 1 ? v == nullptr : (v && *v == k * 10));
    }
}

// Random inserts, lookups and erases checked against std::unordered_map. A small key
// range in a small table forces lots of collisions, growth and backward shifts, which
// is where open addressing goes wrong if it's going to.
void testMatchesUnorderedMap() {
    std::mt19937_64 rng(1);
    std::uniform_int_distribution<uint32_t> keyDist(1, 300);
    std::uniform_int_distribution<int> opDist(0, 2);

    DirectMap<uint32_t, uint32_t> m(2);
    std::unordered_map<uint32_t, uint32_t> expected;
    for (uint32_t step = 0; step < 200'000; step++) {
        const uint32_t key = keyDist(rng);
        switch (opDist(rng)) {
        case 0:
            m.findOrInsert(key) = step;
            expected[key] = step;
            break;
        case 1:
            if (expected.erase(key) == 1) {
                m.erase(key);
            } else {
                assert(throws([&] { m.erase(key); }));
            }
            break;
        default: {
            const uint32_t* v = m.find(key);
            const auto it = expected.find(key);
            assert((v == nullptr) == (it == expected.end()));
            assert(!v || *v == it->second);
        }
        }
        assert(m.empty() == expected.empty());
    }

    for (uint32_t key = 1; key <= 300; key++) {
        const auto it = expected.find(key);
        const uint32_t* v = m.find(key);
        assert(it == expected.end() ? v == nullptr : (v && *v == it->second));
    }
}

void testCapacityMustBePowerOfTwo() {
    assert(throws([] { DirectMap<uint64_t, uint32_t> bad(3); }));
    assert(throws([] { DirectMap<uint64_t, uint32_t> bad(1); })); // hash() would shift by 64
    assert(throws([] { DirectMap<uint64_t, uint32_t> bad(0); }));
}

} // namespace

int main() {
    testInsertFindErase();
    testConstFind();
    testFindOrInsert();
    testGrowsAndKeepsEveryEntry();
    testMatchesUnorderedMap();
    testCapacityMustBePowerOfTwo();
    std::cout << "DirectMapTest passed\n";
}
