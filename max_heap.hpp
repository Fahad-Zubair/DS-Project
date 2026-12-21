#pragma once

#include <cstddef>

using namespace std;

namespace fs {

// Dynamic-array max heap specialized for Accounts, highest risk first.
class MaxHeap {
    Account* items_ = nullptr;
    size_t size_ = 0;
    size_t capacity_ = 0;

    static bool higherPriority(const Account& left, const Account& right) {
        return left.riskScore != right.riskScore ? left.riskScore > right.riskScore : left.id < right.id;
    }
    void grow() {
        const size_t nextCapacity = capacity_ == 0 ? 8 : capacity_ * 2;
        Account* next = new Account[nextCapacity];
        for (size_t i = 0; i < size_; ++i) next[i] = items_[i];
        delete[] items_;
        items_ = next;
        capacity_ = nextCapacity;
    }
    void siftDown(size_t index) {
        while (index * 2 + 1 < size_) {
            size_t child = index * 2 + 1;
            if (child + 1 < size_ && higherPriority(items_[child + 1], items_[child])) ++child;
            if (!higherPriority(items_[child], items_[index])) return;
            Account temp = items_[index]; items_[index] = items_[child]; items_[child] = temp;
            index = child;
        }
    }

public:
    MaxHeap() = default;
    MaxHeap(const MaxHeap&) = delete;
    MaxHeap& operator=(const MaxHeap&) = delete;
    ~MaxHeap() { delete[] items_; }

    void insert(const Account& item) {
        if (size_ == capacity_) grow();
        size_t index = size_++;
        items_[index] = item;
        while (index > 0) {
            const size_t parent = (index - 1) / 2;
            if (!higherPriority(items_[index], items_[parent])) break;
            Account temp = items_[index]; items_[index] = items_[parent]; items_[parent] = temp;
            index = parent;
        }
    }
    bool extractMax(Account& result) {
        if (size_ == 0) return false;
        result = items_[0];
        items_[0] = items_[--size_];
        if (size_ > 0) siftDown(0);
        return true;
    }
};

} // namespace fs
