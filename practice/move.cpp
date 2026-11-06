//
// Created by Davidson Poole on 10/21/26.
//

#include <algorithm>
#include <cstring>

class Mover {
public:

    //constructor
    Mover() : data(nullptr), size(0) {}

    //copy ctor
    Mover(const Mover& m) : size(m.size) {
        if (size == 0) { data = nullptr; return; }
        data = new char[size];
        memcpy(data, m.data, size);
    }

    //destructor
    ~Mover() {
        delete[] data;
    }

    //move ctor
    Mover(Mover&& m) noexcept : data(m.data), size(m.size) {
        m.data = nullptr;
        m.size = 0;
    }

    void swap(Mover& a, Mover& b) noexcept {
        std::swap(a.data, b.data);
        std::swap(a.size, b.size);
    }

    //copy AND move assignment
    Mover& operator=(Mover m) noexcept {
        swap(*this, m);
        return *this;
    }

private:
    char* data;
    std::size_t size;
};
