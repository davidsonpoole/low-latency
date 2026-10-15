#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "OrderBook.h"
template<typename K>
struct DirectMap {

    struct Entry {
        K key = 0;
        uint32_t value = -1;
    };

    explicit DirectMap(size_t cap) : cap(cap), mask(cap-1) {
        m.resize(cap);
    }

    size_t probe(K key) const {

        size_t i = key;
        size_t s=0;
        while (m[i & mask].key && m[i & mask].key != key && s!=cap) {
            i++;
            s++;
        }

        return i & mask;
    }

    uint32_t find(K key) const {

        size_t idx = probe(key);

        return m[idx].key == key ? m[idx].value : NIL;
    }

    void insert(K key, uint32_t value) {


        size_t idx = probe(key);

        if (m[idx].key && m[idx].key == key) {
            // already present
            return;
        }
        if (m[idx].key) {
            throw std::runtime_error("At capacity\n");
        }

        m[idx] = {key, value};
    }

    void erase(K key) {

        size_t idx = probe(key);

        if (!m[idx].key || m[idx].key != key) {
            // element doesn't exist
            throw std::runtime_error("element doesn't exist");
        }

        m[idx] = {0,NIL};

        size_t hole=idx;

        for (uint32_t i = (idx+1) & mask; m[i].key && i != (idx & mask); i= (i+1) & mask) {

            size_t home = m[i].key & mask;

            if (((i-home)&mask) >= ((i-hole)&mask)) {
                m[hole] = m[i];
                m[i] = Entry{};
                hole = i;
            }
        }
    }


    std::vector<Entry> m;
    size_t cap;
    size_t mask;

};
