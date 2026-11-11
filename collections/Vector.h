#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <new>

namespace ll {

static constexpr std::size_t DEFAULT_CAPACITY = 16;

template <typename T>
class Vector {
public:
    Vector() noexcept : data_(nullptr), size_(0), capacity_(0) {}

    // destructor
    ~Vector() {
        for (std::size_t i=0; i<size_; i++) {
            data_[i].~T();
        }
        deallocate(data_);
    }

    // copy ctor
    Vector(const Vector& o) : size_(o.size()), capacity_(o.size()) {
        data_ = allocate(size_);
        std::size_t i = 0;
        try {
            for (; i<size_; i++) {
                ::new (data_+i) T(o[i]);
            }
        } catch (...) {
            for (std::size_t j=0; j<i; j++) {
                data_[j].~T();
            }
            deallocate(data_);
            throw;
        }
    }

    // move ctor
    Vector(Vector&& o) noexcept : data_(o.data_), size_(o.size()), capacity_(o.capacity()) {
        o.size_ = 0;
        o.capacity_ = 0;
        o.data_ = nullptr;
    }

    void swap(Vector& o) noexcept {
        std::swap(data_, o.data_);
        std::swap(size_, o.size_);
        std::swap(capacity_, o.capacity_);
    }

    // copy assignment
    Vector& operator=(const Vector& o)     { Vector tmp(o); swap(tmp); return *this; }
    // move assignment
    Vector& operator=(Vector&& o) noexcept { Vector tmp(std::move(o)); swap(tmp); return *this; }

    T&       operator[](std::size_t i)       { return data_[i]; }
    const T& operator[](std::size_t i) const { return data_[i]; }

    void push_back(const T& e) { emplace_back(e); }
    void push_back(T&& e)      { emplace_back(std::move(e)); }

    template <typename... Args>
    T& emplace_back(Args&&... args) {
        if (size_ == capacity_) {
            T tmp(std::forward<Args>(args)...);
            std::size_t capacity = capacity_ ? increaseCapacity(capacity_) : DEFAULT_CAPACITY;
            reserve(capacity);
            ::new (data_ + size_) T(std::move(tmp));
        } else {
            ::new (data_ + size_) T(std::forward<Args>(args)...);
        }

        size_++;
        return data_[size_-1];
    }

    void pop_back() {
        if (size_ == 0) return;
        data_[--size_].~T();
    }

    void reserve(std::size_t capacity) {
        if (capacity <= capacity_) return;
        if (capacity > max_size()) {
            throw std::length_error("bad length");
        }

        T* newArr = allocate(capacity);
        std::size_t i = 0;
        try {
            for (; i< size_; i++) {
                ::new (newArr + i) T(std::move_if_noexcept(data_[i]));
            }
        } catch (...) {
            for (std::size_t j=0; j<i; j++) {
                (newArr + j)->~T();
            }
            deallocate(newArr);
            throw;
        }
        for (std::size_t j=0; j<size_; j++) {
            data_[j].~T();
        }
        deallocate(data_);
        data_ = newArr;
        capacity_ = capacity;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return capacity_;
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

    T* data_;
    std::size_t size_;
    std::size_t capacity_;
};

} // namespace ll
