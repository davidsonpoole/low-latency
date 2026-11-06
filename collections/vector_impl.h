#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <new>

static constexpr std::size_t DEFAULT_CAPACITY = 16;

template <typename T>
class Vector {
public:
    Vector() noexcept : _data(nullptr), _size(0), _capacity(0) {}

    // destructor
    ~Vector() {
        for (std::size_t i=0; i<_size; i++) {
            _data[i].~T();
        }
        deallocate(_data);
    }

    // copy ctor
    Vector(const Vector& o) : _size(o.size()), _capacity(o.size()) {
        _data = allocate(_size);
        std::size_t i = 0;
        try {
            for (; i<_size; i++) {
                ::new (_data+i) T(o[i]);
            }
        } catch (...) {
            for (std::size_t j=0; j<i; j++) {
                _data[j].~T();
            }
            deallocate(_data);
            throw;
        }
    }

    // move ctor
    Vector(Vector&& o) noexcept : _data(o._data), _size(o.size()), _capacity(o.capacity()) {
        o._size = 0;
        o._capacity = 0;
        o._data = nullptr;
    }

    void swap(Vector& o) noexcept {
        std::swap(_data, o._data);
        std::swap(_size, o._size);
        std::swap(_capacity, o._capacity);
    }

    // copy assignment
    Vector& operator=(const Vector& o)     { Vector tmp(o); swap(tmp); return *this; }
    // move assignment
    Vector& operator=(Vector&& o) noexcept { Vector tmp(std::move(o)); swap(tmp); return *this; }

    T&       operator[](std::size_t i)       { return _data[i]; }
    const T& operator[](std::size_t i) const { return _data[i]; }

    void push_back(const T& e) { emplace_back(e); }
    void push_back(T&& e)      { emplace_back(std::move(e)); }

    template <typename... Args>
    T& emplace_back(Args&&... args) {
        if (_size == _capacity) {
            T tmp(std::forward<Args>(args)...);
            std::size_t capacity = _capacity ? increaseCapacity(_capacity) : DEFAULT_CAPACITY;
            reserve(capacity);
            ::new (_data + _size) T(std::move(tmp));
        } else {
            ::new (_data + _size) T(std::forward<Args>(args)...);
        }

        _size++;
        return _data[_size-1];
    }

    void pop_back() {
        if (_size == 0) return;
        _data[--_size].~T();
    }

    void reserve(std::size_t capacity) {
        if (capacity <= _capacity) return;
        if (capacity > max_size()) {
            throw std::length_error("bad length");
        }

        T* newArr = allocate(capacity);
        std::size_t i = 0;
        try {
            for (; i< _size; i++) {
                ::new (newArr + i) T(std::move_if_noexcept(_data[i]));
            }
        } catch (...) {
            for (std::size_t j=0; j<i; j++) {
                (newArr + j)->~T();
            }
            deallocate(newArr);
            throw;
        }
        for (std::size_t j=0; j<_size; j++) {
            _data[j].~T();
        }
        deallocate(_data);
        _data = newArr;
        _capacity = capacity;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return _size;
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return _capacity;
    }

    static constexpr std::size_t max_size() {
        return SIZE_MAX / sizeof(T);
    }

private:

    static std::size_t increaseCapacity(std::size_t capacity) {
        if (capacity == max_size()) {
            throw std::length_error("out of capacity");
        }
        return capacity > max_size() / 2 ? max_size() : capacity * 2;
    }

    static T* allocate(std::size_t n) {
        if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
            return static_cast<T*>(::operator new(n * sizeof(T), std::align_val_t{alignof(T)}));
        } else {
            return static_cast<T*>(::operator new(n * sizeof(T)));
        }
    }

    static void deallocate(T* p) noexcept {
        if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
            ::operator delete(p, std::align_val_t{alignof(T)});
        } else {
            ::operator delete(p);
        }
    }

    T* _data;
    std::size_t _size;
    std::size_t _capacity;
};
