#pragma once

#include <cstddef>

using namespace std;

namespace fs {

// Dynamic-array LIFO stack. Push and pop are amortized O(1).
template <typename T>
class Stack {
    T* items_ = nullptr;
    size_t size_ = 0;
    size_t capacity_ = 0;

    void grow() {
        const size_t nextCapacity = capacity_ == 0 ? 8 : capacity_ * 2;
        T* next = new T[nextCapacity];
        for (size_t i = 0; i < size_; ++i) next[i] = items_[i];
        delete[] items_;
        items_ = next;
        capacity_ = nextCapacity;
    }

public:
    Stack() = default;
    Stack(const Stack&) = delete;
    Stack& operator=(const Stack&) = delete;
    ~Stack() { delete[] items_; }

    void push(const T& item) {
        if (size_ == capacity_) grow();
        items_[size_++] = item;
    }
    bool pop(T& item) {
        if (size_ == 0) return false;
        item = items_[--size_];
        return true;
    }
    void clear() { size_ = 0; }
    size_t size() const { return size_; }
};

} // namespace fs
