#include "DirectMap.h"
#include <iostream>


struct MyValue {

    int a;
};

void printMap(DirectMap<uint64_t>& map) {
    for (int i=0; i<map.cap; i++) {
        std::cout << map.m[i].key << " ";
    }
    std::cout << std::endl;

}

int main() {

    // insert 5 elements
    DirectMap<uint64_t> m(4);

    m.insert(3, new MyValue{});
    m.insert(7, new MyValue{});
    m.insert(7, new MyValue{});
    printMap(m);
    m.erase(3);
    m.erase(3);
    printMap(m);
}
