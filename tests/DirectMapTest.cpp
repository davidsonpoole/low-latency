#include <cassert>
#include <cstdint>
#include <iostream>
#include <stdexcept>

#include "collections/DirectMap.h"

using ll::DirectMap;
using ll::NIL;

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
    DirectMap<uint64_t> m(4);
    assert(m.capacity() == 4);
    assert(m.find(3) == NIL);

    m.insert(3, 30);
    m.insert(3, 99); // already present: keeps the original value
    assert(m.find(3) == 30);

    m.erase(3);
    assert(m.find(3) == NIL);
    assert(throws([&] { m.erase(3); }));
}

void testEraseKeepsCollidingKeysReachable() {
    DirectMap<uint64_t> m(4);
    m.insert(3, 30);
    m.insert(7, 70);  // same home slot as 3, wraps around
    m.insert(11, 110); // same home again
    m.erase(3);
    assert(m.find(7) == 70);
    assert(m.find(11) == 110);
}

void testCapacityLimits() {
    assert(throws([] { DirectMap<uint64_t> bad(3); }));
    assert(throws([] { DirectMap<uint64_t> bad(1); })); // hash() would shift by 64
    assert(throws([] { DirectMap<uint64_t> bad(0); }));

    DirectMap<uint64_t> m(2);
    m.insert(1, 10);
    m.insert(2, 20);
    assert(throws([&] { m.insert(3, 30); }));
}

} // namespace

int main() {
    testInsertFindErase();
    testEraseKeepsCollidingKeysReachable();
    testCapacityLimits();
    std::cout << "DirectMapTest passed\n";
}
