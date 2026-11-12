#include <cassert>
#include <iostream>
#include <string>
#include <utility>

#include "collections/Vector.h"

int main() {
    ll::Vector<std::string> v;
    for (int i = 0; i < 100; i++) {
        v.push_back(std::to_string(i)); // forces several reallocations
    }
    assert(v.size() == 100 && v[99] == "99");

    ll::Vector<std::string> copy(v);
    assert(copy.size() == 100 && copy[0] == "0");

    ll::Vector<std::string> moved(std::move(v));
    assert(moved.size() == 100 && v.size() == 0);

    moved.pop_back();
    assert(moved.size() == 99);

    copy = moved;
    assert(copy.size() == 99);
    std::cout << "VectorTest passed\n";
}
