#pragma once

//  FraudShield - Backend Engine & Custom Data Structures (C++17, zero STL containers)

//  This single header contains everything the program needs except the Qt window:
//
//    PART 1  Small helper functions          (string cleaning, money formatting, min/max/swap)
//    PART 2  Our own data structures         (DynArray, Deque, Stack, Queue, HashTable, MaxHeap)
//    PART 3  Data records                    (Account, Transaction, Alert, ... plain structs)
//    PART 4  TransactionGraph                (who paid whom - directed graph)
//    PART 5  FraudEngine                     (the fraud detection pipeline, scoring, alerts, files, tests)
//
//  How one transaction is processed (FraudEngine::addTransaction):
//    1. validate input  ->  2. add edge to graph  ->  3. sliding-window rules (fan-out, fan-in,
//    structuring, pass-through)  ->  4. cycle search (DFS)  ->  5. linked-group search  ->  6. risk score
//    -> new patterns create alerts that wait in a FIFO queue for the investigator.
//
//  Only std::string and file streams are used from the standard library; every container is our own.

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace fs {

// PART 1 - HELPERS
// Swaps two values. Uses "move" so it is cheap even for big objects (used by heap sort).
template <typename T> inline void fsSwap(T &a, T &b) {
    T t = static_cast<T &&>(a);
    a = static_cast<T &&>(b);
    b = static_cast<T &&>(t);
}
// Returns the smaller of two values.
template <typename T> inline T fsMin(const T &a, const T &b) {
    return (a < b) ? a : b;
}
// Returns the larger of two values.
template <typename T> inline T fsMax(const T &a, const T &b) {
    return (a > b) ? a : b;
}

// Removes spaces, tabs and line breaks from both ends of a string.
inline std::string trimStr(const std::string &s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
        ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
        --b;
    return s.substr(a, b - a);
}
// Returns a lower-case copy of the text (English letters only). Used for case-insensitive compares.
inline std::string toLowerStr(std::string s) {
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] = static_cast<char>(s[i] - 'A' + 'a');
    return s;
}
// Makes text safe for a comma-separated file: commas become ";" and line breaks become spaces.
inline std::string sanitizeCsv(const std::string &s) {
    std::string o;
    o.reserve(s.size());
    for (char c : s)
        o += (c == ',' ? ';' : (c == '\r' || c == '\n') ? ' ' : c);
    return trimStr(o);
}
// Formats a number as money text with thousand separators, e.g. 85000 -> "Rs. 85,000".
inline std::string formatMoney(double amount) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(0) << amount;
    std::string raw = oss.str(), pfx, grp;
    if (!raw.empty() && raw[0] == '-') {
        pfx = "-";
        raw = raw.substr(1);
    }
    for (int i = static_cast<int>(raw.size()) - 1, c = 0; i >= 0; --i) {
        grp.insert(grp.begin(), raw[static_cast<size_t>(i)]);
        if (++c == 3 && i > 0) {
            grp.insert(grp.begin(), ',');
            c = 0;
        }
    }
    return "Rs. " + pfx + grp;
}

// 1. DynArray<T> - Manual Dynamic Array (2x resizing, O(1) amortized append)
// PART 2 - OUR OWN DATA STRUCTURES
// DynArray: a growing array (like std::vector). When it is full it allocates a block twice as big and moves the
// elements over, so appending costs O(1) on average.
template <typename T> class DynArray {
    // data_ = the memory block, size_ = elements in use, cap_ = slots available.
    T *data_ = nullptr;
    int size_ = 0, cap_ = 0;
    // Private: gets a new block with room for nc elements, moves the old elements into it, frees the old block.
    void reallocate(int nc) {
        T *nx = new T[nc];
        for (int i = 0; i < size_; ++i)
            nx[i] = static_cast<T &&>(data_[i]);
        delete[] data_;
        data_ = nx;
        cap_ = nc;
    }

public:
    // Creates an empty array (no memory yet).
    DynArray() = default;
    // Destructor: frees the memory.
    ~DynArray() { delete[] data_; }
    // Copy constructor: makes an independent (deep) copy of another array.
    DynArray(const DynArray &o) : size_(o.size_), cap_(o.size_) {
        if (cap_ > 0) {
            data_ = new T[cap_];
            for (int i = 0; i < size_; ++i)
                data_[i] = o.data_[i];
        }
    }
    // Copy assignment: replaces this array's content with a deep copy of o.
    DynArray &operator=(const DynArray &o) {
        if (this == &o)
            return *this;
        T *nx = o.size_ > 0 ? new T[o.size_] : nullptr;
        for (int i = 0; i < o.size_; ++i)
            nx[i] = o.data_[i];
        delete[] data_;
        data_ = nx;
        size_ = cap_ = o.size_;
        return *this;
    }
    // Move constructor: takes over the other array's memory instead of copying it.
    DynArray(DynArray &&o) noexcept : data_(o.data_), size_(o.size_), cap_(o.cap_) {
        o.data_ = nullptr;
        o.size_ = o.cap_ = 0;
    }
    // Move assignment: same idea, for "a = std::move(b)" situations.
    DynArray &operator=(DynArray &&o) noexcept {
        if (this != &o) {
            delete[] data_;
            data_ = o.data_;
            size_ = o.size_;
            cap_ = o.cap_;
            o.data_ = nullptr;
            o.size_ = o.cap_ = 0;
        }
        return *this;
    }
    // Makes sure there is room for at least mc elements so later appends do not need to reallocate.
    void reserve(int mc) {
        if (mc > cap_)
            reallocate(mc);
    }
    // Changes the size to ns; any new slots are filled with the value fv.
    void resize(int ns, const T &fv = T()) {
        if (ns > cap_)
            reallocate(fsMax(ns, cap_ ? cap_ * 2 : 8));
        for (int i = size_; i < ns; ++i)
            data_[i] = fv;
        size_ = ns;
    }
    // Appends a copy of v at the end (doubles the capacity first if the array is full).
    void pushBack(const T &v) {
        if (size_ >= cap_)
            reallocate(cap_ ? cap_ * 2 : 8);
        data_[size_++] = v;
    }
    // Appends v by moving it in (no copy). Same behaviour otherwise.
    void pushBack(T &&v) {
        if (size_ >= cap_)
            reallocate(cap_ ? cap_ * 2 : 8);
        data_[size_++] = static_cast<T &&>(v);
    }
    // Removes the last element (does nothing if empty).
    void popBack() {
        if (size_ > 0)
            --size_;
    }
    // Removes the element at position idx by shifting every later element one place to the left. O(n).
    void removeAt(int idx) {
        for (int i = idx; i >= 0 && i < size_ - 1; ++i)
            data_[i] = static_cast<T &&>(data_[i + 1]);
        if (idx >= 0 && idx < size_)
            --size_;
    }
    // Forgets all elements (the memory block is kept so it can be reused).
    void clear() { size_ = 0; }
    // Number of elements stored.
    int size() const { return size_; }
    // True when there are no elements.
    bool empty() const { return size_ == 0; }
    // Access element i for reading/writing (no bounds check, so i must be valid).
    T &operator[](int i) { return data_[i]; }
    // Access element i for reading only.
    const T &operator[](int i) const { return data_[i]; }
    // The last element (array must not be empty).
    T &back() { return data_[size_ - 1]; }
    // The last element, read-only.
    const T &back() const { return data_[size_ - 1]; }
    // Linear search: true if the array holds a value equal to v.
    bool containsValue(const T &v) const {
        for (int i = 0; i < size_; ++i)
            if (data_[i] == v)
                return true;
        return false;
    }
};

// Splits one line of a CSV file at every comma and trims each piece.
// Example: "A, B,C" -> ["A", "B", "C"].
inline DynArray<std::string> splitCsvLine(const std::string &line) {
    DynArray<std::string> parts;
    std::string cur;
    for (char c : line) {
        if (c == ',') {
            parts.pushBack(trimStr(cur));
            cur.clear();
        } else
            cur += c;
    }
    parts.pushBack(trimStr(cur));
    return parts;
}

// 2. Deque<T> - Doubly-Linked Deque (O(1) ends) for Sliding Windows
// Deque (double-ended queue): a doubly linked list. Items can be added or removed at BOTH ends in O(1).
// The engine keeps one per account for each sliding time window (old items leave at the front, new ones join at
// the back).
template <typename T> class Deque {
    // One link of the list: a value plus pointers to the previous and next link.
    struct Node {
        T value;
        Node *prev = nullptr;
        Node *next = nullptr;
        // Creates a node that stores v.
        explicit Node(const T &v) : value(v) {}
    };
    // head_ = front (oldest) node, tail_ = back (newest) node, size_ = how many nodes.
    Node *head_ = nullptr;
    Node *tail_ = nullptr;
    int size_ = 0;
    // Private helper: appends a copy of every element of o (front to back).
    void copyFrom(const Deque &o) {
        for (Node *c = o.head_; c; c = c->next)
            pushBack(c->value);
    }

public:
    // Creates an empty deque.
    Deque() = default;
    // Destructor: deletes every node.
    ~Deque() { clear(); }
    // Copy constructor (deep copy).
    Deque(const Deque &o) { copyFrom(o); }
    // Copy assignment (deep copy).
    Deque &operator=(const Deque &o) {
        if (this != &o) {
            clear();
            copyFrom(o);
        }
        return *this;
    }
    // Move constructor: takes over the other deque's nodes.
    Deque(Deque &&o) noexcept : head_(o.head_), tail_(o.tail_), size_(o.size_) {
        o.head_ = o.tail_ = nullptr;
        o.size_ = 0;
    }
    // Move assignment.
    Deque &operator=(Deque &&o) noexcept {
        if (this != &o) {
            clear();
            head_ = o.head_;
            tail_ = o.tail_;
            size_ = o.size_;
            o.head_ = o.tail_ = nullptr;
            o.size_ = 0;
        }
        return *this;
    }
    // Adds v at the FRONT in O(1).
    void pushFront(const T &v) {
        Node *n = new Node(v);
        n->next = head_;
        if (head_)
            head_->prev = n;
        else
            tail_ = n;
        head_ = n;
        ++size_;
    }
    // Adds v at the BACK in O(1).
    void pushBack(const T &v) {
        Node *n = new Node(v);
        n->prev = tail_;
        if (tail_)
            tail_->next = n;
        else
            head_ = n;
        tail_ = n;
        ++size_;
    }
    // Removes the front element. Returns false if the deque was empty.
    bool popFront() {
        if (!head_)
            return false;
        Node *d = head_;
        head_ = d->next;
        if (head_)
            head_->prev = nullptr;
        else
            tail_ = nullptr;
        delete d;
        --size_;
        return true;
    }
    // Removes the back element. Returns false if the deque was empty.
    bool popBack() {
        if (!tail_)
            return false;
        Node *d = tail_;
        tail_ = d->prev;
        if (tail_)
            tail_->next = nullptr;
        else
            head_ = nullptr;
        delete d;
        --size_;
        return true;
    }
    // Pointer to the front value, or nullptr if empty (so nothing is copied).
    const T *front() const { return head_ ? &head_->value : nullptr; }
    // Pointer to the back value, or nullptr if empty.
    const T *back() const { return tail_ ? &tail_->value : nullptr; }
    // True when there are no elements.
    bool empty() const { return size_ == 0; }
    // Number of elements.
    int size() const { return size_; }
    // Deletes all nodes and makes the deque empty.
    void clear() {
        while (head_) {
            Node *d = head_;
            head_ = d->next;
            delete d;
        }
        tail_ = nullptr;
        size_ = 0;
    }
    // Copies the deque (front to back) into a DynArray so it can be looped over with an index.
    DynArray<T> toArray() const {
        DynArray<T> a;
        a.reserve(size_);
        for (Node *c = head_; c; c = c->next)
            a.pushBack(c->value);
        return a;
    }
};

// 3. Stack<T> (LIFO, O(1)) & 4. Queue<T> (FIFO, O(1)) built on custom DynArray/Deque
// Stack: last-in-first-out. Built on top of DynArray (the top of the stack is the last array element).
// Used for the explicit stack of the DFS searches and for the Undo history.
template <typename T> class Stack {
    // The storage.
    DynArray<T> buf_;

public:
    // Puts v on top of the stack.
    void push(const T &v) { buf_.pushBack(v); }
    // Removes the top element and copies it into out. Returns false if the stack is empty.
    bool pop(T &out) {
        if (buf_.empty())
            return false;
        out = buf_.back();
        buf_.popBack();
        return true;
    }
    // Removes the top element and throws it away. Returns false if the stack is empty.
    bool pop() {
        if (buf_.empty())
            return false;
        buf_.popBack();
        return true;
    }
    // Looks at the top element without removing it (nullptr if empty).
    const T *peek() const { return buf_.empty() ? nullptr : &buf_.back(); }
    // True when the stack has no elements.
    bool empty() const { return buf_.empty(); }
    // Number of elements on the stack.
    int size() const { return buf_.size(); }
    // Removes everything.
    void clear() { buf_.clear(); }
};

// Queue: first-in-first-out. Built on top of Deque. The investigator's alerts wait here, oldest alert first.
template <typename T> class Queue {
    // The storage.
    Deque<T> dq_;

public:
    // Joins the end of the line.
    void enqueue(const T &v) { dq_.pushBack(v); }
    // Puts v back at the FRONT of the line (used by Undo so a restored alert is handled next).
    void pushFront(const T &v) { dq_.pushFront(v); }
    // Takes the first element out of the line and copies it into out. False if the queue is empty.
    bool dequeue(T &out) {
        if (dq_.empty())
            return false;
        out = *dq_.front();
        dq_.popFront();
        return true;
    }
    // Looks at the first element without removing it (nullptr if empty).
    const T *front() const { return dq_.front(); }
    // True when nobody is waiting.
    bool empty() const { return dq_.empty(); }
    // How many elements are waiting.
    int size() const { return dq_.size(); }
    // Removes everything.
    void clear() { dq_.clear(); }
    // Copies the queue (first to last) into a DynArray, e.g. to show it in a table.
    DynArray<T> toArray() const { return dq_.toArray(); }
};

// 5. HashTable<K, V> - Chained Hash Table + Dynamic Rehashing (O(1) avg lookup)
// HashTable support - hash functions turn a key into a big number.
// This one is FNV-1a for text keys: it mixes every character so similar strings still give different numbers.
inline uint64_t fsHashKey(const std::string &k) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : k) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}
// Hash for an integer key (shuffles the bits so consecutive numbers do not fill buckets in order).
inline uint64_t fsHashKey(int k) {
    uint64_t x = static_cast<uint64_t>(k);
    x = ((x >> 16) ^ x) * 0x45d9f3bULL;
    return ((x >> 16) ^ x) * 0x45d9f3bULL >> 16 ^ x;
}

// HashTable: stores key -> value pairs. The hash number picks a "bucket"; keys that land in the same bucket are
// chained in a small linked list. When the table is more than 75% full it doubles in size and re-inserts
// everything, so lookup, insert and delete stay O(1) on average.
template <typename K, typename V> class HashTable {
    // One stored pair. "next" links to the next pair in the same bucket.
    struct Entry {
        K key;
        V value;
        Entry *next;
        // Creates an entry.
        Entry(const K &k, const V &v, Entry *n) : key(k), value(v), next(n) {}
    };
    // buckets_ = array of chain heads, bCount_ = number of buckets, count_ = number of stored pairs.
    Entry **buckets_ = nullptr;
    int bCount_ = 0, count_ = 0;
    // Private: allocates n empty buckets.
    void init(int n) {
        bCount_ = n;
        buckets_ = new Entry *[bCount_]();
        count_ = 0;
    }
    // Private: which bucket (0..m-1) a key belongs to.
    int idxOf(const K &k, int m) const { return static_cast<int>(fsHashKey(k) % static_cast<uint64_t>(m)); }
    // Private: grows the table to nb buckets and moves every entry into its new bucket.
    void rehash(int nb) {
        Entry **nxt = new Entry *[nb]();
        for (int i = 0; i < bCount_; ++i)
            for (Entry *c = buckets_[i]; c;) {
                Entry *n = c->next;
                int b = idxOf(c->key, nb);
                c->next = nxt[b];
                nxt[b] = c;
                c = n;
            }
        delete[] buckets_;
        buckets_ = nxt;
        bCount_ = nb;
    }
    // Private helper for copying: inserts every pair of o into this table.
    void copyFrom(const HashTable &o) {
        init(o.bCount_ ? o.bCount_ : 31);
        for (int i = 0; i < o.bCount_; ++i)
            for (Entry *c = o.buckets_[i]; c; c = c->next)
                put(c->key, c->value);
    }

public:
    // Creates an empty table with initB buckets (at least 7).
    explicit HashTable(int initB = 31) { init(initB < 7 ? 7 : initB); }
    // Destructor: deletes all entries and the bucket array.
    ~HashTable() {
        clear();
        delete[] buckets_;
    }
    // Copy constructor (deep copy).
    HashTable(const HashTable &o) { copyFrom(o); }
    // Copy assignment (deep copy).
    HashTable &operator=(const HashTable &o) {
        if (this != &o) {
            clear();
            delete[] buckets_;
            copyFrom(o);
        }
        return *this;
    }
    // Move constructor.
    HashTable(HashTable &&o) noexcept : buckets_(o.buckets_), bCount_(o.bCount_), count_(o.count_) {
        o.buckets_ = nullptr;
        o.bCount_ = o.count_ = 0;
    }
    // Move assignment.
    HashTable &operator=(HashTable &&o) noexcept {
        if (this != &o) {
            clear();
            delete[] buckets_;
            buckets_ = o.buckets_;
            bCount_ = o.bCount_;
            count_ = o.count_;
            o.buckets_ = nullptr;
            o.bCount_ = o.count_ = 0;
        }
        return *this;
    }
    // Inserts the pair, or updates the value if the key already exists. Grows the table when it gets too full.
    void put(const K &k, const V &v) {
        if (!buckets_)
            init(31);
        if ((count_ + 1) * 4 > bCount_ * 3)
            rehash(bCount_ * 2 + 1);
        int b = idxOf(k, bCount_);
        for (Entry *c = buckets_[b]; c; c = c->next)
            if (c->key == k) {
                c->value = v;
                return;
            }
        buckets_[b] = new Entry(k, v, buckets_[b]);
        ++count_;
    }
    // Finds the value for key k and returns a pointer to it (so it can be changed), or nullptr if k is missing.
    V *get(const K &k) {
        if (!buckets_)
            return nullptr;
        for (Entry *c = buckets_[idxOf(k, bCount_)]; c; c = c->next)
            if (c->key == k)
                return &c->value;
        return nullptr;
    }
    // Same as above for a read-only table.
    const V *get(const K &k) const {
        if (!buckets_)
            return nullptr;
        for (Entry *c = buckets_[idxOf(k, bCount_)]; c; c = c->next)
            if (c->key == k)
                return &c->value;
        return nullptr;
    }
    // True if the key exists.
    bool contains(const K &k) const { return get(k) != nullptr; }
    // Deletes the pair with key k. Returns false if there was none.
    bool remove(const K &k) {
        if (!buckets_)
            return false;
        int b = idxOf(k, bCount_);
        Entry *p = nullptr;
        for (Entry *c = buckets_[b]; c; p = c, c = c->next)
            if (c->key == k) {
                if (p)
                    p->next = c->next;
                else
                    buckets_[b] = c->next;
                delete c;
                --count_;
                return true;
            }
        return false;
    }
    // Deletes every pair (the bucket array stays).
    void clear() {
        if (!buckets_)
            return;
        for (int i = 0; i < bCount_; ++i)
            while (buckets_[i]) {
                Entry *d = buckets_[i];
                buckets_[i] = d->next;
                delete d;
            }
        count_ = 0;
    }
    // Number of stored pairs.
    int size() const { return count_; }
    // True when the table holds nothing.
    bool empty() const { return count_ == 0; }
    // All keys in an array (in no particular order).
    DynArray<K> keys() const {
        DynArray<K> o;
        o.reserve(count_);
        for (int i = 0; i < bCount_; ++i)
            for (Entry *c = buckets_[i]; c; c = c->next)
                o.pushBack(c->key);
        return o;
    }
    // All values in an array (in no particular order).
    DynArray<V> values() const {
        DynArray<V> o;
        o.reserve(count_);
        for (int i = 0; i < bCount_; ++i)
            for (Entry *c = buckets_[i]; c; c = c->next)
                o.pushBack(c->value);
        return o;
    }
};

// 6. MaxHeap<T, LessCmp> & HeapSort (O(log n) / O(n log n))
// MaxHeap: a binary heap stored in an array. The biggest item is always at position 0.
// "LessCmp" is a small comparison class: less(a, b) is true when a should rank BELOW b.
// Used to rank accounts by risk score and to sort transactions by time (heap sort, O(n log n)).
template <typename T, typename LessCmp> class MaxHeap {
    // data_ = the heap array, less_ = the comparison rule.
    DynArray<T> data_;
    LessCmp less_;
    // Fixes the heap from position i downwards: swaps the item with its larger child until both children are
    // smaller.
    // n = how many array slots are currently part of the heap.
    static void siftDown(DynArray<T> &a, int n, int i, const LessCmp &cmp) {
        while (true) {
            int lg = i, l = 2 * i + 1, r = 2 * i + 2;
            if (l < n && cmp(a[lg], a[l]))
                lg = l;
            if (r < n && cmp(a[lg], a[r]))
                lg = r;
            if (lg == i)
                break;
            fsSwap(a[i], a[lg]);
            i = lg;
        }
    }

public:
    // Adds v at the end, then "bubbles it up" past smaller parents. O(log n).
    void insert(const T &v) {
        data_.pushBack(v);
        for (int i = data_.size() - 1; i > 0;) {
            int p = (i - 1) / 2;
            if (less_(data_[p], data_[i])) {
                fsSwap(data_[p], data_[i]);
                i = p;
            } else
                break;
        }
    }
    // Removes the biggest item and copies it into out. False if the heap is empty. O(log n).
    bool extractMax(T &out) {
        if (data_.empty())
            return false;
        out = data_[0];
        data_[0] = data_.back();
        data_.popBack();
        if (!data_.empty())
            siftDown(data_, data_.size(), 0, less_);
        return true;
    }
    // Sorts the array from biggest to smallest: builds a heap, then repeatedly takes the maximum out. O(n log
    // n).
    static void heapSortDescending(DynArray<T> &a) {
        int n = a.size();
        if (n <= 1)
            return;
        LessCmp cmp;
        for (int i = n / 2 - 1; i >= 0; --i)
            siftDown(a, n, i, cmp);
        DynArray<T> out;
        out.reserve(n);
        for (int hs = n; hs > 0;) {
            out.pushBack(a[0]);
            a[0] = a[--hs];
            if (hs > 0)
                siftDown(a, hs, 0, cmp);
        }
        a = static_cast<DynArray<T> &&>(out);
    }
    // Sorts the array from smallest to biggest, in place: swaps the maximum to the end, shrinks the heap,
    // repeats.
    static void heapSortAscending(DynArray<T> &a) {
        int n = a.size();
        if (n <= 1)
            return;
        LessCmp cmp;
        for (int i = n / 2 - 1; i >= 0; --i)
            siftDown(a, n, i, cmp);
        for (int i = n - 1; i > 0; --i) {
            fsSwap(a[0], a[i]);
            siftDown(a, i, 0, cmp);
        }
    }
};

// Domain Models
// PART 3 - DATA RECORDS (plain structs)
// FraudConfig: every number the detection rules use. Defaults are here; fraudshield_config.txt overrides them.
struct FraudConfig {
    double reportingLimit = 100000.0, structuringMinPct = 90.0, structuringMaxPct = 99.0,
           rapidPassMinAmount = 50000.0, rapidPassRatioPct = 85.0;
    int structuringMinCount = 3, structuringWindowHours = 24, fanOutThreshold = 10, fanInThreshold = 10,
        fanWindowMinutes = 60, rapidPassWindowMinutes = 60;
    int pointsCircular = 40, pointsFan = 25, pointsStructuring = 15, pointsLinkedGroup = 15,
        pointsRapidPass = 15, highRiskThreshold = 70, mediumRiskThreshold = 40;
};
// WindowTx: a small summary of a transaction kept inside the sliding windows (who the other side was, how much,
// when).
struct WindowTx {
    std::string txId, counterpartyId;
    double amount = 0.0;
    long long epochSec = 0;
};
// Account: one bank account, its risk flags/score, and the three sliding windows used by the rules.
struct Account {
    std::string id, name, phone, address, deviceId;
    double balance = 0.0;
    bool isFrozen = false;
    bool hasCircular = false, hasFanOut = false, hasFanIn = false, hasStructuring = false,
         hasLinkedGroup = false, hasRapidPassThrough = false;
    int riskScore = 0, linkedGroupId = -1;
    std::string riskLevel = "LOW";
    Deque<WindowTx> outWindow1h, inWindow1h, structWindow24h;
    // Clears every flag, the score and the windows so the analysis can start again from zero.
    void resetRiskSignals() {
        hasCircular = hasFanOut = hasFanIn = hasStructuring = hasLinkedGroup = hasRapidPassThrough = false;
        riskScore = 0;
        linkedGroupId = -1;
        riskLevel = "LOW";
        outWindow1h.clear();
        inWindow1h.clear();
        structWindow24h.clear();
    }
};
// Comparison rule for the heap: higher risk score ranks higher; equal scores are ordered by ID.
struct AccountRiskLess {
    bool operator()(const Account &a, const Account &b) const {
        return a.riskScore != b.riskScore ? a.riskScore < b.riskScore : a.id > b.id;
    }
};
// Transaction: one money transfer. "epochSec" is the time in seconds, so times can be subtracted easily.
struct Transaction {
    std::string txId, fromId, toId;
    double amount = 0.0;
    std::string timestampStr;
    long long epochSec = 0;
    bool isCycleEdge = false;
    std::string flagSummary;
};
// Comparison rule that orders transactions by time (then by ID). Used by heap sort before re-analysis.
struct TxTimeLess {
    bool operator()(const Transaction &a, const Transaction &b) const {
        return a.epochSec != b.epochSec ? a.epochSec < b.epochSec : a.txId < b.txId;
    }
};
// GraphEdge: one arrow of the network (= one transaction) from account fromId to account toId.
struct GraphEdge {
    std::string txId;
    int fromIdx = -1, toIdx = -1;
    std::string fromId, toId;
    double amount = 0.0;
    bool isCycleEdge = false;
};

// 7. TransactionGraph - Weighted Directed Adjacency List (O(1) addEdge)
// PART 4 - TRANSACTION GRAPH
// A directed, weighted graph stored as adjacency lists: every account is a node, every transaction is an arrow
// from the sender to the receiver (the weight is the amount).
class TransactionGraph {
    // idToIdx_ = account ID -> node number, idxToId_ = node number -> account ID, adjOut_[u] = list of arrows
    // leaving node u, edgeCount_ = total arrows.
    HashTable<std::string, int> idToIdx_;
    DynArray<std::string> idxToId_;
    DynArray<DynArray<GraphEdge>> adjOut_;
    int edgeCount_ = 0;

public:
    // Makes sure the account has a node (creates it if new) and returns its node number.
    int ensureNode(const std::string &id) {
        if (int *ex = idToIdx_.get(id))
            return *ex;
        int idx = idxToId_.size();
        idToIdx_.put(id, idx);
        idxToId_.pushBack(id);
        adjOut_.pushBack(DynArray<GraphEdge>());
        return idx;
    }
    // Node number for an account ID, or -1 if it is not in the graph.
    int getNodeIndex(const std::string &id) const {
        const int *p = idToIdx_.get(id);
        return p ? *p : -1;
    }
    // Account ID for a node number ("" if the number is invalid).
    std::string getNodeId(int i) const { return (i >= 0 && i < idxToId_.size()) ? idxToId_[i] : ""; }
    // Adds the arrow sender -> receiver for this transaction. Returns false if either account has no node.
    bool addEdge(const Transaction &tx) {
        int u = getNodeIndex(tx.fromId), v = getNodeIndex(tx.toId);
        if (u < 0 || v < 0)
            return false;
        adjOut_[u].pushBack(GraphEdge{tx.txId, u, v, tx.fromId, tx.toId, tx.amount, tx.isCycleEdge});
        ++edgeCount_;
        return true;
    }
    // Marks the arrow that belongs to transaction txId as part of a circular loop (drawn red in the GUI).
    void markEdgeAsCycle(const std::string &txId) {
        for (int u = 0; u < adjOut_.size(); ++u)
            for (int j = 0; j < adjOut_[u].size(); ++j)
                if (adjOut_[u][j].txId == txId)
                    adjOut_[u][j].isCycleEdge = true;
    }
    // All arrows leaving node u.
    const DynArray<GraphEdge> &outEdges(int u) const { return adjOut_[u]; }
    // Number of nodes (accounts) in the graph.
    int vertexCount() const { return idxToId_.size(); }
    // Removes all nodes and arrows.
    void clear() {
        idToIdx_.clear();
        idxToId_.clear();
        adjOut_.clear();
        edgeCount_ = 0;
    }
    // A copy of every arrow in the graph (the GUI uses this to draw the network).
    DynArray<GraphEdge> allEdges() const {
        DynArray<GraphEdge> o;
        o.reserve(edgeCount_);
        for (int u = 0; u < adjOut_.size(); ++u)
            for (int j = 0; j < adjOut_[u].size(); ++j)
                o.pushBack(adjOut_[u][j]);
        return o;
    }
};

// DetectedPattern: one finding of the engine (type, main account, text explanation, points, time).
struct DetectedPattern {
    std::string patternId, type, primaryAccountId, description;
    DynArray<std::string> involvedAccounts;
    std::string timestampStr;
    int points = 0;
};
// LinkedGroup: a cluster of accounts that share a phone number, address or device.
struct LinkedGroup {
    int groupId = 0;
    DynArray<std::string> accountIds, sharedAttributes;
    bool isRisky = false;
};
// Alert: a task for the investigator, created from a detected pattern. Status starts as "PENDING".
struct Alert {
    std::string alertId, accountId, patternType, severity, details, timestampStr, status = "PENDING",
                                                                                  investigatorNote;
};
// UndoAction: remembers an alert review (the alert as it was and whether the account was frozen) so it can be
// undone.
struct UndoAction {
    Alert previousAlert;
    bool previousAccountFrozen = false;
    std::string actionTaken;
};
// TestResult: outcome of one built-in unit test.
struct TestResult {
    std::string name;
    bool passed = false;
    std::string message;
};

// Checks that text looks like "YYYY-MM-DD HH:MM:SS" and is a REAL date (month 1-12, correct days per month,
// leap years), then converts it to seconds since 1970 in outEpoch. Returns false and a message in outErr if
// invalid.
inline bool parseTimestamp(const std::string &str, long long &outEpoch, std::string &outErr) {
    std::string s = trimStr(str);
    if (s.size() != 19 || s[4] != '-' || s[7] != '-' || (s[10] != ' ' && s[10] != 'T') || s[13] != ':' ||
        s[16] != ':') {
        outErr = "Must be YYYY-MM-DD HH:MM:SS";
        return false;
    }
    // Helper: reads "len" digits starting at position pos into v. Returns false if a non-digit is found.
    auto pd = [&](int pos, int len, int &v) {
        v = 0;
        for (int i = 0; i < len; ++i) {
            char c = s[static_cast<size_t>(pos + i)];
            if (c < '0' || c > '9')
                return false;
            v = v * 10 + (c - '0');
        }
        return true;
    };
    int Y, M, D, h, m, sec;
    if (!pd(0, 4, Y) || !pd(5, 2, M) || !pd(8, 2, D) || !pd(11, 2, h) || !pd(14, 2, m) || !pd(17, 2, sec)) {
        outErr = "Non-numeric date";
        return false;
    }
    if (Y < 1970 || Y > 2100 || M < 1 || M > 12 || D < 1 || D > 31 || h > 23 || m > 59 || sec > 59) {
        outErr = "Date/time out of range";
        return false;
    }
    // Days in each month (February has 29 days in a leap year).
    int md[] = {31, 28 + ((Y % 4 == 0 && Y % 100 != 0) || Y % 400 == 0), 31, 30, 31, 30, 31, 31, 30, 31, 30,
                31};
    if (D > md[M - 1]) {
        outErr = "Invalid day for month";
        return false;
    }
    // Converts the calendar date to a day number (standard "days from civil" formula) and then to seconds.
    int y = Y - (M <= 2 ? 1 : 0), era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    int doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    outEpoch =
        (static_cast<long long>(era) * 146097LL + doe - 719468LL) * 86400LL + h * 3600LL + m * 60LL + sec;
    return true;
}

// Core 5-Stage Fraud Detection Engine
// PART 5 - FRAUD ENGINE
// The brain of the program. It owns all accounts and transactions, runs the detection rules, keeps the risk
// scores, the alert queue and the undo stack, and loads/saves the text files. The GUI only calls its public
// functions.
class FraudEngine {
    // Settings and data owned by the engine:
    // config_ = thresholds and points; accounts_ = all accounts by ID; transactions_ = every transaction in
    // time order.
    FraudConfig config_;
    HashTable<std::string, Account> accounts_;
    // Sets used to avoid duplicates: txIds_ = used transaction IDs, seenAlerts_ = "account|pattern" pairs that
    // already produced an alert, seenPatterns_ = keys of patterns that were already recorded.
    HashTable<std::string, bool> txIds_, seenAlerts_, seenPatterns_;
    DynArray<Transaction> transactions_;
    // graph_ = who paid whom; patterns_ = findings; linkedGroups_ = clusters of related accounts.
    TransactionGraph graph_;
    DynArray<DetectedPattern> patterns_;
    DynArray<LinkedGroup> linkedGroups_;
    // alertQueue_ = alerts waiting for the investigator (FIFO); reviewedAlerts_ = history; undoStack_ = last
    // reviews (LIFO).
    Queue<Alert> alertQueue_;
    DynArray<Alert> reviewedAlerts_;
    Stack<UndoAction> undoStack_;
    // Counters used to make IDs like ALT-1 and PAT-1, and the path of the config file.
    int nextAlertSeq_ = 1, nextPatternSeq_ = 1;
    std::string configPath_ = "fraudshield_config.txt";

    // PRIVATE DETECTION STAGES
    // Adds a short label (e.g. "Fan-Out") to the transaction's flag text, once only.
    void addFlag(Transaction &tx, const std::string &f) {
        if (tx.flagSummary.find(f) == std::string::npos) {
            if (!tx.flagSummary.empty())
                tx.flagSummary += "; ";
            tx.flagSummary += f;
        }
    }
    // Records a detected pattern (only once per key) and, if this account has not yet been alerted for this
    // pattern type, puts a new alert in the queue. Alert severity comes from the points: 40+ HIGH, 25+ MEDIUM,
    // otherwise LOW.
    void addPatternAndAlert(const std::string &pKey, const std::string &type, const std::string &accId,
                            const std::string &desc, const DynArray<std::string> &inv, const std::string &ts,
                            int pts) {
        if (seenPatterns_.contains(pKey))
            return;
        seenPatterns_.put(pKey, true);
        patterns_.pushBack(
            DetectedPattern{"PAT-" + std::to_string(nextPatternSeq_++), type, accId, desc, inv, ts, pts});
        if (!seenAlerts_.contains(accId + "|" + type)) {
            seenAlerts_.put(accId + "|" + type, true);
            alertQueue_.enqueue(Alert{"ALT-" + std::to_string(nextAlertSeq_++), accId, type,
                                      pts >= 40 ? "HIGH" : (pts >= 25 ? "MEDIUM" : "LOW"), desc, ts,
                                      "PENDING", ""});
        }
    }
    // STAGE: CIRCULAR TRANSFER (A -> B -> C -> A)
    // Called for a new arrow startU -> targetV. If we can walk from targetV back to startU, the new arrow
    // closes a loop.
    // We search with DFS using our own Stack, rebuild the loop, mark its transactions and accounts, and raise a
    // pattern.
    void detectCyclesFromEdge(int startU, int targetV, const std::string &ts) {
        // Step 1: nothing to do for an empty graph or a self-loop.
        int nodeCount = graph_.vertexCount();
        if (nodeCount <= 0 || startU < 0 || targetV < 0 || startU == targetV)
            return;
        // Step 2: DFS from targetV looking for startU. "visited" avoids loops in the search, "parent" remembers
        // which node each node was reached from (and parentTx the transaction used), so the path can be
        // rebuilt.
        DynArray<int> visited, parent;
        visited.resize(nodeCount, 0);
        parent.resize(nodeCount, -1);
        DynArray<std::string> parentTx;
        parentTx.resize(nodeCount, "");
        Stack<int> dfs;
        dfs.push(targetV);
        visited[targetV] = 1;
        bool found = false;
        for (int cur; dfs.pop(cur);) {
            if (cur == startU) {
                found = true;
                break;
            }
            const DynArray<GraphEdge> &edgesOut = graph_.outEdges(cur);
            for (int i = 0; i < edgesOut.size(); ++i)
                if (!visited[edgesOut[i].toIdx]) {
                    visited[edgesOut[i].toIdx] = 1;
                    parent[edgesOut[i].toIdx] = cur;
                    parentTx[edgesOut[i].toIdx] = edgesOut[i].txId;
                    dfs.push(edgesOut[i].toIdx);
                }
        }
        // startU was not reachable: no loop.
        if (!found)
            return;
        // Step 3: rebuild the loop by walking from startU back to targetV through "parent", collecting node IDs
        // and transaction IDs (the new arrow itself is added first).
        Stack<std::string> pathStack;
        DynArray<std::string> cycleNodes, cycleTxIds;
        const DynArray<GraphEdge> &startEdges = graph_.outEdges(startU);
        for (int i = startEdges.size() - 1; i >= 0; --i)
            if (startEdges[i].toIdx == targetV) {
                cycleTxIds.pushBack(startEdges[i].txId);
                break;
            }
        for (int cur = startU; cur != -1 && cur != targetV; cur = parent[cur]) {
            pathStack.push(graph_.getNodeId(cur));
            if (!parentTx[cur].empty())
                cycleTxIds.pushBack(parentTx[cur]);
        }
        pathStack.push(graph_.getNodeId(targetV));
        pathStack.push(graph_.getNodeId(startU));
        for (std::string nodeId; pathStack.pop(nodeId);)
            cycleNodes.pushBack(nodeId);
        // A loop needs at least 2 different accounts.
        int cycleLen = cycleNodes.size() - 1;
        if (cycleLen < 2)
            return;
        // Step 4: write the loop in a standard form that starts at the smallest account ID, so the same loop
        // found again later gets the same signature and is not reported twice.
        int minPos = 0;
        for (int i = 1; i < cycleLen; ++i)
            if (cycleNodes[i] < cycleNodes[minPos])
                minPos = i;
        std::string signature = "CYCLE:";
        for (int k = 0; k < cycleLen; ++k)
            signature += (k ? "->" : "") + cycleNodes[(minPos + k) % cycleLen];
        // Step 5: mark each transaction of the loop as circular (in the graph and in the transaction list).
        for (int i = 0; i < cycleTxIds.size(); ++i) {
            graph_.markEdgeAsCycle(cycleTxIds[i]);
            for (int t = 0; t < transactions_.size(); ++t)
                if (transactions_[t].txId == cycleTxIds[i]) {
                    transactions_[t].isCycleEdge = true;
                    addFlag(transactions_[t], "Circular Transfer");
                }
        }
        // Step 6: flag every account on the loop and record the pattern (+alert) with a readable description.
        std::string pathText;
        for (int i = 0; i < cycleNodes.size(); ++i) {
            pathText += (i ? " -> " : "") + cycleNodes[i];
            if (Account *a = accounts_.get(cycleNodes[i]))
                a->hasCircular = true;
        }
        addPatternAndAlert(signature, "Circular Transfer", graph_.getNodeId(startU),
                           "Circular loop: " + pathText, cycleNodes, ts, config_.pointsCircular);
    }
    // STAGE: SLIDING-WINDOW RULES (fan-out, fan-in, structuring, rapid pass-through)
    // Each account keeps Deques of its recent transactions. For every new transaction we push it at the back,
    // pop old entries (older than the window) from the front, and then check the rules on what is left.
    void processSlidingWindows(Transaction &tx) {
        // sender / receiver = the two accounts of this transaction.
        Account *sender = accounts_.get(tx.fromId), *receiver = accounts_.get(tx.toId);
        if (!sender || !receiver)
            return;
        // Window lengths converted to seconds (fan rules, structuring rule, pass-through rule).
        long long fanWindowSec = config_.fanWindowMinutes * 60LL,
                  structWindowSec = config_.structuringWindowHours * 3600LL,
                  passWindowSec = config_.rapidPassWindowMinutes * 60LL;
        // Helper: removes entries older than "win" seconds from the FRONT of the deque, then adds the new one
        // at the BACK.
        auto trimPush = [](Deque<WindowTx> &dq, const WindowTx &item, long long win) {
            while (!dq.empty() && (item.epochSec - dq.front()->epochSec) > win)
                dq.popFront();
            dq.pushBack(item);
        };
        // RULE 1 - FAN-OUT: one account pays many DIFFERENT accounts within the window.
        // Count the distinct receivers in the sender's last-hour deque.
        trimPush(sender->outWindow1h, WindowTx{tx.txId, tx.toId, tx.amount, tx.epochSec}, fanWindowSec);
        HashTable<std::string, bool> distinctReceivers(31);
        DynArray<WindowTx> outList = sender->outWindow1h.toArray();
        for (int i = 0; i < outList.size(); ++i)
            distinctReceivers.put(outList[i].counterpartyId, true);
        if (distinctReceivers.size() >= config_.fanOutThreshold) {
            sender->hasFanOut = true;
            addFlag(tx, "Fan-Out");
            DynArray<std::string> involved = distinctReceivers.keys();
            involved.pushBack(sender->id);
            addPatternAndAlert("FANOUT:" + sender->id, "Fan-Out", sender->id,
                               sender->id + " paid " + std::to_string(distinctReceivers.size()) +
                                   " accounts in " + std::to_string(config_.fanWindowMinutes) + "m",
                               involved, tx.timestampStr, config_.pointsFan);
        }
        // RULE 2 - FAN-IN: many DIFFERENT accounts pay one account within the window.
        // Count the distinct senders in the receiver's last-hour deque.
        trimPush(receiver->inWindow1h, WindowTx{tx.txId, tx.fromId, tx.amount, tx.epochSec}, fanWindowSec);
        HashTable<std::string, bool> distinctSenders(31);
        DynArray<WindowTx> inList = receiver->inWindow1h.toArray();
        for (int i = 0; i < inList.size(); ++i)
            distinctSenders.put(inList[i].counterpartyId, true);
        if (distinctSenders.size() >= config_.fanInThreshold) {
            receiver->hasFanIn = true;
            addFlag(tx, "Fan-In");
            DynArray<std::string> involved = distinctSenders.keys();
            involved.pushBack(receiver->id);
            addPatternAndAlert("FANIN:" + receiver->id, "Fan-In", receiver->id,
                               receiver->id + " received from " + std::to_string(distinctSenders.size()) +
                                   " accounts in " + std::to_string(config_.fanWindowMinutes) + "m",
                               involved, tx.timestampStr, config_.pointsFan);
        }
        // RULE 3 - STRUCTURING: several payments just below the reporting limit within 24 hours.
        // Count the sender's payments whose amount is between minNear% and maxNear% of the limit.
        trimPush(sender->structWindow24h, WindowTx{tx.txId, tx.toId, tx.amount, tx.epochSec},
                 structWindowSec);
        double minNear = config_.reportingLimit * (config_.structuringMinPct / 100.0),
               maxNear = config_.reportingLimit * (config_.structuringMaxPct / 100.0);
        DynArray<WindowTx> structList = sender->structWindow24h.toArray();
        int nearCount = 0;
        double nearSum = 0.0;
        for (int i = 0; i < structList.size(); ++i)
            if (structList[i].amount >= minNear && structList[i].amount <= maxNear) {
                ++nearCount;
                nearSum += structList[i].amount;
            }
        if (nearCount >= config_.structuringMinCount) {
            sender->hasStructuring = true;
            addFlag(tx, "Structuring");
            DynArray<std::string> involved;
            involved.pushBack(sender->id);
            addPatternAndAlert("STRUCT:" + sender->id, "Structuring", sender->id,
                               sender->id + " made " + std::to_string(nearCount) + " transfers (" +
                                   formatMoney(nearSum) + ") near " + formatMoney(config_.reportingLimit),
                               involved, tx.timestampStr, config_.pointsStructuring);
        }
        // RULE 4 - RAPID PASS-THROUGH: money comes in and (almost all of it) goes straight out.
        // Sum what the sender received within the window; if it is big enough and this payment forwards most of
        // it, flag it.
        DynArray<WindowTx> recentIn = sender->inWindow1h.toArray();
        double incomingTotal = 0.0;
        std::string firstSource;
        for (int i = 0; i < recentIn.size(); ++i)
            if (tx.epochSec - recentIn[i].epochSec >= 0 &&
                tx.epochSec - recentIn[i].epochSec <= passWindowSec) {
                incomingTotal += recentIn[i].amount;
                if (firstSource.empty())
                    firstSource = recentIn[i].counterpartyId;
            }
        if (incomingTotal >= config_.rapidPassMinAmount &&
            tx.amount >= incomingTotal * (config_.rapidPassRatioPct / 100.0)) {
            sender->hasRapidPassThrough = true;
            addFlag(tx, "Rapid Pass-Through");
            DynArray<std::string> involved;
            if (!firstSource.empty())
                involved.pushBack(firstSource);
            involved.pushBack(sender->id);
            involved.pushBack(tx.toId);
            addPatternAndAlert("PASS:" + sender->id, "Rapid Pass-Through", sender->id,
                               sender->id + " received " + formatMoney(incomingTotal) + " and forwarded " +
                                   formatMoney(tx.amount) + " to " + tx.toId,
                               involved, tx.timestampStr, config_.pointsRapidPass);
        }
    }
    // STAGE: LINKED GROUPS
    // Accounts that share a phone number, address or device may be controlled by the same person. We index the
    // accounts by those values, connect accounts that share one, and find each connected cluster with a DFS.
    void detectLinkedGroups() {
        linkedGroups_.clear();
        DynArray<std::string> ids = accounts_.keys();
        int accountCount = ids.size();
        if (accountCount == 0)
            return;
        // Step 1: three indexes (value -> list of account numbers that use that value).
        HashTable<std::string, DynArray<int>> phoneIdx(accountCount * 2 + 7),
            addressIdx(accountCount * 2 + 7), deviceIdx(accountCount * 2 + 7);
        // Helper: cleans the value (trim, lower-case, ignore empty / "-" / "n/a") and adds the account to that
        // value's list.
        auto indexValue = [](HashTable<std::string, DynArray<int>> &t, const std::string &v, int idx) {
            std::string k = toLowerStr(trimStr(v));
            if (k.empty() || k == "-" || k == "accountCount/a")
                return;
            if (DynArray<int> *l = t.get(k))
                l->pushBack(idx);
            else {
                DynArray<int> a;
                a.pushBack(idx);
                t.put(k, a);
            }
        };
        // Fill the three indexes with every account's phone, address and device.
        for (int i = 0; i < accountCount; ++i)
            if (const Account *a = accounts_.get(ids[i])) {
                indexValue(phoneIdx, a->phone, i);
                indexValue(addressIdx, a->address, i);
                indexValue(deviceIdx, a->deviceId, i);
            }
        // Step 2: build a small graph of accounts - two accounts are neighbours if they share any value.
        DynArray<DynArray<int>> neighbors;
        neighbors.resize(accountCount);
        // Helper: for every list in an index, connect all accounts in that list to each other.
        auto linkSharedValues = [&](const HashTable<std::string, DynArray<int>> &tbl) {
            DynArray<DynArray<int>> indexLists = tbl.values();
            for (int g = 0; g < indexLists.size(); ++g)
                for (int i = 0; i < indexLists[g].size(); ++i)
                    for (int j = i + 1; j < indexLists[g].size(); ++j) {
                        int u = indexLists[g][i], v = indexLists[g][j];
                        if (!neighbors[u].containsValue(v))
                            neighbors[u].pushBack(v);
                        if (!neighbors[v].containsValue(u))
                            neighbors[v].pushBack(u);
                    }
        };
        linkSharedValues(phoneIdx);
        linkSharedValues(addressIdx);
        linkSharedValues(deviceIdx);
        // Step 3: DFS over this account graph; every DFS run collects one cluster (connected group of
        // accounts).
        DynArray<int> visited;
        visited.resize(accountCount, 0);
        int nextGroupId = 1;
        for (int i = 0; i < accountCount; ++i) {
            if (visited[i] || neighbors[i].empty())
                continue;
            LinkedGroup lg;
            lg.groupId = nextGroupId++;
            Stack<int> dfs;
            dfs.push(i);
            visited[i] = 1;
            DynArray<int> component;
            for (int u; dfs.pop(u);) {
                component.pushBack(u);
                lg.accountIds.pushBack(ids[u]);
                for (int k = 0; k < neighbors[u].size(); ++k)
                    if (!visited[neighbors[u][k]]) {
                        visited[neighbors[u][k]] = 1;
                        dfs.push(neighbors[u][k]);
                    }
            }
            if (lg.accountIds.size() < 2)
                continue;
            // Step 4: inside the cluster count how often each phone / address / device appears, and check
            // whether any member already shows another fraud signal.
            HashTable<std::string, int> phoneCounts(13), addressCounts(13), deviceCounts(13);
            bool hasOtherSignal = false, sharesDevice = false, sharesPhone = false, sharesAddress = false;
            auto countValue = [](HashTable<std::string, int> &t, const std::string &r) {
                std::string k = trimStr(r);
                if (!k.empty() && k != "-") {
                    int *p = t.get(k);
                    t.put(k, p ? *p + 1 : 1);
                }
            };
            for (int c = 0; c < component.size(); ++c)
                if (const Account *a = accounts_.get(ids[component[c]])) {
                    if (a->hasCircular || a->hasFanOut || a->hasFanIn || a->hasStructuring ||
                        a->hasRapidPassThrough)
                        hasOtherSignal = true;
                    countValue(phoneCounts, a->phone);
                    countValue(addressCounts, a->address);
                    countValue(deviceCounts, a->deviceId);
                }
            auto collectShared = [&](const HashTable<std::string, int> &t, const std::string &label,
                                     bool &flag) {
                DynArray<std::string> keyList = t.keys();
                for (int k = 0; k < keyList.size(); ++k)
                    if (*t.get(keyList[k]) >= 2) {
                        flag = true;
                        lg.sharedAttributes.pushBack(label + keyList[k]);
                    }
            };
            collectShared(phoneCounts, "Phone: ", sharesPhone);
            collectShared(addressCounts, "Address: ", sharesAddress);
            collectShared(deviceCounts, "Device: ", sharesDevice);
            // Step 5: the cluster is RISKY if it has 3+ accounts, shares a phone or a device, or a member
            // already has another signal.
            // (Sharing only an address between 2 clean accounts is just "watch", not risky.)
            lg.isRisky = (lg.accountIds.size() >= 3) || sharesDevice || sharesPhone || hasOtherSignal;
            // Give every member its group number and, for risky groups, the "linked group" flag.
            for (int c = 0; c < component.size(); ++c)
                if (Account *a = accounts_.get(ids[component[c]])) {
                    a->linkedGroupId = lg.groupId;
                    if (lg.isRisky)
                        a->hasLinkedGroup = true;
                }
            // Risky group: build the text (accounts + shared values) and record the pattern / alert.
            if (lg.isRisky) {
                std::string attrText, accountText;
                for (int s = 0; s < lg.sharedAttributes.size(); ++s)
                    attrText += (s ? ", " : "") + lg.sharedAttributes[s];
                for (int a = 0; a < lg.accountIds.size(); ++a)
                    accountText += (a ? ", " : "") + lg.accountIds[a];
                addPatternAndAlert(
                    "LINKED:" + std::to_string(lg.groupId), "Linked Group", lg.accountIds[0],
                    "Group #" + std::to_string(lg.groupId) + " (" + accountText + ") [" + attrText + "]",
                    lg.accountIds,
                    transactions_.empty() ? "2026-11-01 00:00:00" : transactions_.back().timestampStr,
                    config_.pointsLinkedGroup);
            }
            linkedGroups_.pushBack(lg);
        }
    }
    // STAGE: RISK SCORE
    // For every account: add the points of each signal it has (fan-out and fan-in share one bucket), cap at
    // 100, then set the level: above the HIGH threshold = HIGH, at/above the MEDIUM threshold = MEDIUM, else
    // LOW.
    void recomputeRiskScores() {
        DynArray<std::string> ids = accounts_.keys();
        for (int i = 0; i < ids.size(); ++i)
            if (Account *a = accounts_.get(ids[i])) {
                int sc = (a->hasCircular ? config_.pointsCircular : 0) +
                         ((a->hasFanOut || a->hasFanIn) ? config_.pointsFan : 0) +
                         (a->hasStructuring ? config_.pointsStructuring : 0) +
                         (a->hasLinkedGroup ? config_.pointsLinkedGroup : 0) +
                         (a->hasRapidPassThrough ? config_.pointsRapidPass : 0);
                a->riskScore = fsMin(100, sc);
                a->riskLevel = a->riskScore > config_.highRiskThreshold
                                   ? "HIGH"
                                   : (a->riskScore >= config_.mediumRiskThreshold ? "MEDIUM" : "LOW");
            }
    }

// PUBLIC FUNCTIONS (called by the GUI and the tests)
// -- Settings --
public:
    // Read-only access to the current settings.
    const FraudConfig &config() const { return config_; }
    // Replaces the settings and re-runs the whole analysis with them.
    void setConfig(const FraudConfig &c) {
        config_ = c;
        reanalyzeAll(false);
    }
    // Reads "key=value" lines from the config file into the settings. Unknown keys and bad numbers are ignored.
    // Returns false if the file cannot be opened.
    bool loadConfig(const std::string &path = "fraudshield_config.txt") {
        configPath_ = path;
        std::ifstream fin(path);
        if (!fin.is_open())
            return false;
        for (std::string line; std::getline(fin, line);) {
            line = trimStr(line);
            if (line.empty() || line[0] == '#')
                continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            std::string k = trimStr(line.substr(0, eq)), v = trimStr(line.substr(eq + 1));
            try {
                if (k == "reporting_limit")
                    config_.reportingLimit = std::stod(v);
                else if (k == "structuring_min_pct")
                    config_.structuringMinPct = std::stod(v);
                else if (k == "structuring_max_pct")
                    config_.structuringMaxPct = std::stod(v);
                else if (k == "structuring_min_count")
                    config_.structuringMinCount = std::stoi(v);
                else if (k == "structuring_window_hours")
                    config_.structuringWindowHours = std::stoi(v);
                else if (k == "fan_out_threshold")
                    config_.fanOutThreshold = std::stoi(v);
                else if (k == "fan_in_threshold")
                    config_.fanInThreshold = std::stoi(v);
                else if (k == "fan_window_minutes")
                    config_.fanWindowMinutes = std::stoi(v);
                else if (k == "rapid_passthrough_window_minutes")
                    config_.rapidPassWindowMinutes = std::stoi(v);
                else if (k == "rapid_passthrough_min_amount")
                    config_.rapidPassMinAmount = std::stod(v);
                else if (k == "rapid_passthrough_ratio_pct")
                    config_.rapidPassRatioPct = std::stod(v);
                else if (k == "points_circular")
                    config_.pointsCircular = std::stoi(v);
                else if (k == "points_fan")
                    config_.pointsFan = std::stoi(v);
                else if (k == "points_structuring")
                    config_.pointsStructuring = std::stoi(v);
                else if (k == "points_linked_group")
                    config_.pointsLinkedGroup = std::stoi(v);
                else if (k == "points_rapid_passthrough")
                    config_.pointsRapidPass = std::stoi(v);
                else if (k == "high_risk_threshold")
                    config_.highRiskThreshold = std::stoi(v);
                else if (k == "medium_risk_threshold")
                    config_.mediumRiskThreshold = std::stoi(v);
            } catch (...) {}
        }
        return true;
    }
    // Writes the current settings to the config file in the same "key=value" format.
    bool saveConfig(const std::string &path = "") const {
        std::ofstream f(path.empty() ? configPath_ : path);
        if (!f.is_open())
            return false;
        f << "# FraudShield Config\nreporting_limit=" << std::fixed << std::setprecision(0)
          << config_.reportingLimit << "\nstructuring_min_pct=" << config_.structuringMinPct
          << "\nstructuring_max_pct=" << config_.structuringMaxPct
          << "\nstructuring_min_count=" << config_.structuringMinCount
          << "\nstructuring_window_hours=" << config_.structuringWindowHours
          << "\nfan_out_threshold=" << config_.fanOutThreshold
          << "\nfan_in_threshold=" << config_.fanInThreshold
          << "\nfan_window_minutes=" << config_.fanWindowMinutes
          << "\nrapid_passthrough_window_minutes=" << config_.rapidPassWindowMinutes
          << "\nrapid_passthrough_min_amount=" << config_.rapidPassMinAmount
          << "\nrapid_passthrough_ratio_pct=" << config_.rapidPassRatioPct
          << "\npoints_circular=" << config_.pointsCircular << "\npoints_fan=" << config_.pointsFan
          << "\npoints_structuring=" << config_.pointsStructuring
          << "\npoints_linked_group=" << config_.pointsLinkedGroup
          << "\npoints_rapid_passthrough=" << config_.pointsRapidPass
          << "\nhigh_risk_threshold=" << config_.highRiskThreshold
          << "\nmedium_risk_threshold=" << config_.mediumRiskThreshold << "\n";
        return true;
    }
    // -- Accounts --
    // Validates and adds a new account (needs ID + name, unique ID, balance not negative), then re-runs the
    // analysis.
    // On failure returns false and puts the reason in err.
    bool addAccount(const Account &in, std::string &err) {
        Account a = in;
        a.id = trimStr(a.id);
        a.name = sanitizeCsv(a.name);
        a.phone = sanitizeCsv(a.phone);
        a.address = sanitizeCsv(a.address);
        a.deviceId = sanitizeCsv(a.deviceId);
        if (a.id.empty() || a.name.empty()) {
            err = "ID and Name required.";
            return false;
        }
        if (accounts_.contains(a.id)) {
            err = "Account ID exists.";
            return false;
        }
        if (a.balance < 0.0) {
            err = "Negative balance.";
            return false;
        }
        a.resetRiskSignals();
        accounts_.put(a.id, a);
        graph_.ensureNode(a.id);
        reanalyzeAll(false);
        return true;
    }
    // Changes name, contact details, balance and frozen status of an existing account (ID cannot change).
    bool updateAccount(const Account &in, std::string &err) {
        Account *ex = accounts_.get(trimStr(in.id));
        if (!ex) {
            err = "Account not found.";
            return false;
        }
        if (trimStr(in.name).empty() || in.balance < 0.0) {
            err = "Invalid name or balance.";
            return false;
        }
        ex->name = sanitizeCsv(in.name);
        ex->phone = sanitizeCsv(in.phone);
        ex->address = sanitizeCsv(in.address);
        ex->deviceId = sanitizeCsv(in.deviceId);
        ex->balance = in.balance;
        ex->isFrozen = in.isFrozen;
        reanalyzeAll(false);
        return true;
    }
    // Deletes an account AND every transaction that involves it, then rebuilds everything (alerts are reset
    // too).
    bool deleteAccount(const std::string &accId, std::string &err) {
        std::string id = trimStr(accId);
        if (!accounts_.remove(id)) {
            err = "Account not found.";
            return false;
        }
        DynArray<Transaction> kept;
        txIds_.clear();
        for (int i = 0; i < transactions_.size(); ++i)
            if (transactions_[i].fromId != id && transactions_[i].toId != id) {
                kept.pushBack(transactions_[i]);
                txIds_.put(transactions_[i].txId, true);
            }
        transactions_ = static_cast<DynArray<Transaction> &&>(kept);
        reanalyzeAll(true);
        return true;
    }
    // Looks up an account by ID (O(1)). Returns nullptr if it does not exist.
    const Account *findAccount(const std::string &id) const { return accounts_.get(trimStr(id)); }
    // -- Transactions --
    // MAIN ENTRY POINT. Validates (non-empty new ID, both accounts exist, not a self-transfer, amount > 0, real
    // date), updates the balances, then runs the detection stages. If the transaction is not older than the
    // last one, the stages run just for it; if it is older, the whole analysis is rebuilt in time order.
    bool addTransaction(const std::string &txIdIn, const std::string &fIn, const std::string &tIn, double amt,
                        const std::string &tsIn, std::string &err) {
        std::string txId = trimStr(txIdIn), fId = trimStr(fIn), tId = trimStr(tIn), ts = trimStr(tsIn);
        if (txId.empty() || txIds_.contains(txId)) {
            err = txId.empty() ? "Empty Tx ID." : "Duplicate Tx ID.";
            return false;
        }
        if (!accounts_.contains(fId) || !accounts_.contains(tId)) {
            err = "Unknown account.";
            return false;
        }
        if (fId == tId) {
            err = "Self-transfer rejected.";
            return false;
        }
        if (amt <= 0.0 || std::isnan(amt) || std::isinf(amt)) {
            err = "Amount must be > 0.";
            return false;
        }
        long long ep = 0;
        if (!parseTimestamp(ts, ep, err))
            return false;
        // Input is valid: create the record and store it.
        Transaction tx{txId, fId, tId, amt, ts, ep, false, ""};
        bool chrono = transactions_.empty() || ep >= transactions_.back().epochSec;
        txIds_.put(txId, true);
        transactions_.pushBack(tx);
        if (Account *s = accounts_.get(fId))
            s->balance = fsMax(0.0, s->balance - amt);
        if (Account *r = accounts_.get(tId))
            r->balance += amt;
        // Normal case (time moves forward): add the arrow, then run the sliding-window rules, cycle search,
        // linked groups and risk score for this one transaction.
        if (chrono) {
            int u = graph_.ensureNode(fId), v = graph_.ensureNode(tId);
            graph_.addEdge(transactions_.back());
            processSlidingWindows(transactions_.back());
            detectCyclesFromEdge(u, v, ts);
            detectLinkedGroups();
            recomputeRiskScores();
        } else
            reanalyzeAll(false);
        return true;
    }
    // Throws away all results and recomputes them from the raw accounts and transactions: sorts the
    // transactions by time (heap sort), replays each one through the stages, then finds linked groups and
    // scores.
    // resetAlerts = true also clears the alert queue, history and undo stack.
    void reanalyzeAll(bool resetAlerts) {
        graph_.clear();
        patterns_.clear();
        linkedGroups_.clear();
        seenPatterns_.clear();
        nextPatternSeq_ = 1;
        if (resetAlerts) {
            alertQueue_.clear();
            reviewedAlerts_.clear();
            undoStack_.clear();
            seenAlerts_.clear();
            nextAlertSeq_ = 1;
        }
        DynArray<std::string> ids = accounts_.keys();
        for (int i = 0; i < ids.size(); ++i)
            if (Account *a = accounts_.get(ids[i])) {
                a->resetRiskSignals();
                graph_.ensureNode(a->id);
            }
        if (!transactions_.empty()) {
            MaxHeap<Transaction, TxTimeLess>::heapSortAscending(transactions_);
            for (int i = 0; i < transactions_.size(); ++i) {
                transactions_[i].isCycleEdge = false;
                transactions_[i].flagSummary.clear();
                int u = graph_.ensureNode(transactions_[i].fromId),
                    v = graph_.ensureNode(transactions_[i].toId);
                graph_.addEdge(transactions_[i]);
                processSlidingWindows(transactions_[i]);
                detectCyclesFromEdge(u, v, transactions_[i].timestampStr);
            }
        }
        detectLinkedGroups();
        recomputeRiskScores();
    }
    // -- Alerts --
    // Shows the oldest pending alert without removing it (nullptr if there is none).
    const Alert *peekNextAlert() const { return alertQueue_.front(); }
    // Investigator decision on the oldest alert: CONFIRMED_FRAUD (also freezes the account), ESCALATED or
    // DISMISSED.
    // The alert moves to the history and the action is pushed on the undo stack.
    bool reviewNextAlert(const std::string &dec, const std::string &note, std::string &err) {
        Alert cur;
        if (!alertQueue_.dequeue(cur)) {
            err = "No pending alerts.";
            return false;
        }
        if (dec != "CONFIRMED_FRAUD" && dec != "DISMISSED" && dec != "ESCALATED") {
            alertQueue_.pushFront(cur);
            err = "Invalid decision.";
            return false;
        }
        Account *a = accounts_.get(cur.accountId);
        undoStack_.push(UndoAction{cur, a ? a->isFrozen : false, dec});
        cur.status = dec;
        cur.investigatorNote = sanitizeCsv(note);
        if (dec == "CONFIRMED_FRAUD" && a)
            a->isFrozen = true;
        reviewedAlerts_.pushBack(cur);
        return true;
    }
    // Undoes the most recent review: pops the undo stack, restores the account's frozen state and puts the
    // alert back at the FRONT of the queue as PENDING. rid returns the restored alert's ID.
    bool undoLastReview(std::string &rid, std::string &err) {
        UndoAction u;
        if (!undoStack_.pop(u)) {
            err = "Undo stack empty.";
            return false;
        }
        for (int i = reviewedAlerts_.size() - 1; i >= 0; --i)
            if (reviewedAlerts_[i].alertId == u.previousAlert.alertId) {
                reviewedAlerts_.removeAt(i);
                break;
            }
        if (Account *a = accounts_.get(u.previousAlert.accountId))
            a->isFrozen = u.previousAccountFrozen;
        Alert rest = u.previousAlert;
        rest.status = "PENDING";
        alertQueue_.pushFront(rest);
        rid = rest.alertId;
        return true;
    }
    // -- Read-only information for the GUI --
    // All accounts (or only those with score > 0) sorted from highest to lowest risk using heap sort.
    DynArray<Account> getRankedAccounts(bool suspOnly = false) const {
        DynArray<Account> all = accounts_.values(), out;
        out.reserve(all.size());
        for (int i = 0; i < all.size(); ++i)
            if (!suspOnly || all[i].riskScore > 0)
                out.pushBack(all[i]);
        MaxHeap<Account, AccountRiskLess>::heapSortDescending(out);
        return out;
    }
    // Copy of all transactions.
    DynArray<Transaction> getTransactions() const { return transactions_; }
    // The transaction graph (read-only).
    const TransactionGraph &graph() const { return graph_; }
    // Copy of all detected patterns.
    DynArray<DetectedPattern> getPatterns() const { return patterns_; }
    // Copy of all linked groups.
    DynArray<LinkedGroup> getLinkedGroups() const { return linkedGroups_; }
    // Copy of the alerts waiting in the queue (oldest first).
    DynArray<Alert> getPendingAlerts() const { return alertQueue_.toArray(); }
    // Copy of the already reviewed alerts.
    DynArray<Alert> getReviewedAlerts() const { return reviewedAlerts_; }
    // How many accounts exist.
    int accountCount() const { return accounts_.size(); }
    // How many transactions exist.
    int transactionCount() const { return transactions_.size(); }
    // How many alerts are waiting for review.
    int pendingAlertCount() const { return alertQueue_.size(); }
    // How many reviews can still be undone.
    int undoCount() const { return undoStack_.size(); }
    // How many accounts are currently HIGH risk.
    int highRiskCount() const {
        DynArray<Account> a = accounts_.values();
        int c = 0;
        for (int i = 0; i < a.size(); ++i)
            if (a[i].riskLevel == "HIGH")
                ++c;
        return c;
    }
    // How many accounts have a score above 0.
    int suspiciousAccountCount() const {
        DynArray<Account> a = accounts_.values();
        int c = 0;
        for (int i = 0; i < a.size(); ++i)
            if (a[i].riskScore > 0)
                ++c;
        return c;
    }
    // -- Files and data management --
    // Empties everything: accounts, transactions, graph, patterns, alerts, undo history and ID counters.
    void clearAllData() {
        accounts_.clear();
        txIds_.clear();
        transactions_.clear();
        graph_.clear();
        patterns_.clear();
        linkedGroups_.clear();
        seenAlerts_.clear();
        seenPatterns_.clear();
        alertQueue_.clear();
        reviewedAlerts_.clear();
        undoStack_.clear();
        nextAlertSeq_ = nextPatternSeq_ = 1;
    }
    // Loads accounts from a CSV text file (id,name,phone,address,device,balance[,frozen]). Bad lines are
    // skipped and counted.
    // Returns false only if the file cannot be opened. Re-runs the analysis afterwards.
    bool loadAccountsFromFile(const std::string &path, int &loaded, int &skipped, std::string &err) {
        loaded = skipped = 0;
        std::ifstream fin(path);
        if (!fin.is_open()) {
            err = "Cannot open: " + path;
            return false;
        }
        for (std::string line; std::getline(fin, line);) {
            line = trimStr(line);
            if (line.empty() || line[0] == '#')
                continue;
            DynArray<std::string> c = splitCsvLine(line);
            if (c.size() < 6) {
                ++skipped;
                continue;
            }
            if (toLowerStr(c[0]) == "id" || toLowerStr(c[0]) == "account_id")
                continue;
            Account a;
            a.id = c[0];
            a.name = c[1];
            a.phone = c[2];
            a.address = c[3];
            a.deviceId = c[4];
            try {
                a.balance = std::stod(c[5]);
            } catch (...) {
                ++skipped;
                continue;
            }
            if (c.size() >= 7) {
                std::string f = toLowerStr(c[6]);
                a.isFrozen = (f == "1" || f == "true" || f == "frozen");
            }
            if (a.id.empty() || a.name.empty() || a.balance < 0.0 || accounts_.contains(a.id)) {
                ++skipped;
                continue;
            }
            accounts_.put(a.id, a);
            graph_.ensureNode(a.id);
            ++loaded;
        }
        reanalyzeAll(false);
        return true;
    }
    // Loads transactions from a CSV text file (id,from,to,amount,timestamp). A line is skipped if it has
    // missing fields, a duplicate ID, an unknown account, a self-transfer, a bad amount or a bad date. Re-runs
    // the analysis afterwards.
    bool loadTransactionsFromFile(const std::string &path, int &loaded, int &skipped,
                                  DynArray<std::string> &errs, std::string &fatal) {
        loaded = skipped = 0;
        std::ifstream fin(path);
        if (!fin.is_open()) {
            fatal = "Cannot open: " + path;
            return false;
        }
        int ln = 0;
        for (std::string line; std::getline(fin, line);) {
            ++ln;
            line = trimStr(line);
            if (line.empty() || line[0] == '#')
                continue;
            DynArray<std::string> c = splitCsvLine(line);
            if (c.size() < 5) {
                ++skipped;
                errs.pushBack("Line " + std::to_string(ln));
                continue;
            }
            if (toLowerStr(c[0]) == "tx_id" || toLowerStr(c[0]) == "txid")
                continue;
            double amt = 0.0;
            try {
                amt = std::stod(c[3]);
            } catch (...) {
                ++skipped;
                continue;
            }
            long long ep = 0;
            std::string tsErr;
            if (c[0].empty() || txIds_.contains(c[0]) || !accounts_.contains(c[1]) ||
                !accounts_.contains(c[2]) || c[1] == c[2] || amt <= 0.0 || !parseTimestamp(c[4], ep, tsErr)) {
                ++skipped;
                errs.pushBack("Line " + std::to_string(ln));
                continue;
            }
            txIds_.put(c[0], true);
            transactions_.pushBack(Transaction{c[0], c[1], c[2], amt, c[4], ep, false, ""});
            ++loaded;
        }
        reanalyzeAll(false);
        return true;
    }
    // Writes all accounts (highest risk first) to a CSV text file.
    bool saveAccountsToFile(const std::string &path) const {
        std::ofstream f(path);
        if (!f.is_open())
            return false;
        f << "# account_id,name,phone,address,device_id,balance,is_frozen\n";
        DynArray<Account> l = getRankedAccounts(false);
        for (int i = 0; i < l.size(); ++i)
            f << l[i].id << "," << sanitizeCsv(l[i].name) << "," << sanitizeCsv(l[i].phone) << ","
              << sanitizeCsv(l[i].address) << "," << sanitizeCsv(l[i].deviceId) << "," << std::fixed
              << std::setprecision(2) << l[i].balance << "," << (l[i].isFrozen ? "1" : "0") << "\n";
        return true;
    }
    // Writes all transactions to a CSV text file.
    bool saveTransactionsToFile(const std::string &path) const {
        std::ofstream f(path);
        if (!f.is_open())
            return false;
        f << "# tx_id,from_id,to_id,amount,timestamp\n";
        for (int i = 0; i < transactions_.size(); ++i)
            f << transactions_[i].txId << "," << transactions_[i].fromId << "," << transactions_[i].toId
              << "," << std::fixed << std::setprecision(2) << transactions_[i].amount << ","
              << transactions_[i].timestampStr << "\n";
        return true;
    }
    // Writes pending and reviewed alerts to a CSV text file.
    bool saveAlertsToFile(const std::string &path) const {
        std::ofstream f(path);
        if (!f.is_open())
            return false;
        f << "# alert_id,account_id,pattern_type,severity,timestamp,status,details,note\n";
        // Helper: writes one alert per line.
        auto wr = [&](const DynArray<Alert> &arr) {
            for (int i = 0; i < arr.size(); ++i)
                f << arr[i].alertId << "," << arr[i].accountId << "," << sanitizeCsv(arr[i].patternType)
                  << "," << arr[i].severity << "," << arr[i].timestampStr << "," << arr[i].status << ","
                  << sanitizeCsv(arr[i].details) << "," << sanitizeCsv(arr[i].investigatorNote) << "\n";
        };
        wr(alertQueue_.toArray());
        wr(reviewedAlerts_);
        return true;
    }
    // Loads alerts from a CSV text file back into the queue / history and keeps the ID counter ahead of the
    // loaded IDs.
    bool loadAlertsFromFile(const std::string &path, int &loaded) {
        loaded = 0;
        std::ifstream fin(path);
        if (!fin.is_open())
            return false;
        alertQueue_.clear();
        reviewedAlerts_.clear();
        seenAlerts_.clear();
        int maxN = 0;
        for (std::string line; std::getline(fin, line);) {
            line = trimStr(line);
            if (line.empty() || line[0] == '#')
                continue;
            DynArray<std::string> c = splitCsvLine(line);
            if (c.size() < 7 || toLowerStr(c[0]) == "alert_id")
                continue;
            Alert a{c[0], c[1], c[2], c[3], c[6], c[4], c[5], c.size() >= 8 ? c[7] : ""};
            seenAlerts_.put(a.accountId + "|" + a.patternType, true);
            if (a.status == "PENDING")
                alertQueue_.enqueue(a);
            else
                reviewedAlerts_.pushBack(a);
            if (a.alertId.size() > 4 && a.alertId.substr(0, 4) == "ALT-") {
                try {
                    maxN = fsMax(maxN, std::stoi(a.alertId.substr(4)));
                } catch (...) {}
            }
            ++loaded;
        }
        nextAlertSeq_ = fsMax(nextAlertSeq_, maxN + 1);
        return true;
    }
    // Writes a human-readable audit report: summary numbers, risk ranking, detected patterns and linked groups.
    bool exportTextReport(const std::string &path) const {
        std::ofstream f(path);
        if (!f.is_open())
            return false;
        f << "=== FRAUDSHIELD RISK AUDIT REPORT ===\nAccounts: " << accountCount()
          << " | Suspicious: " << suspiciousAccountCount() << " | High-Risk: " << highRiskCount()
          << " | Tx: " << transactionCount() << " | Pending: " << pendingAlertCount()
          << "\n\n-- RISK RANKING --\n";
        DynArray<Account> rk = getRankedAccounts(false);
        for (int i = 0; i < rk.size(); ++i)
            f << "#" << (i + 1) << " " << rk[i].id << " (" << rk[i].name << ") " << rk[i].riskScore
              << "/100 [" << rk[i].riskLevel << "]" << (rk[i].isFrozen ? " [FROZEN]" : "") << "\n";
        f << "\n-- DETECTED PATTERNS --\n";
        for (int i = 0; i < patterns_.size(); ++i)
            f << "[" << patterns_[i].patternId << "] " << patterns_[i].type << " (+" << patterns_[i].points
              << ") | " << patterns_[i].description << "\n";
        f << "\n-- LINKED GROUPS --\n";
        for (int i = 0; i < linkedGroups_.size(); ++i) {
            f << "Group #" << linkedGroups_[i].groupId
              << (linkedGroups_[i].isRisky ? " [RISKY] " : " [WATCH] ");
            for (int j = 0; j < linkedGroups_[i].accountIds.size(); ++j)
                f << (j ? ", " : "") << linkedGroups_[i].accountIds[j];
            f << "\n";
        }
        return true;
    }
    // -- Demo data and self-test --
    // Built-in demo data: 16 accounts and 32 transactions with one planted example of every pattern. Used by
    // the "Load Demo Dataset" fallback and by the unit tests.
    void generateRealisticDemoDataset() {
        clearAllData();
        // Seed: the fixed values of one demo account.
        struct Seed {
            const char *id, *nm, *ph, *ad, *dv;
            double bal;
        } s[] = {{"ACC-1001", "Ayesha Siddiqui", "0300-4411220", "F-10 Islamabad", "DEV-881A", 480000},
                 {"ACC-1002", "Bilal Ahmed", "0321-7788991", "G-9/4 Islamabad", "DEV-992B", 315000},
                 {"ACC-1003", "Zainab Tariq", "0333-5522114", "Bahria Ph4 Rwp", "DEV-304C", 620000},
                 {"ACC-1004", "Usman Raza", "0300-4411220", "F-10 Islamabad", "DEV-881A", 190000},
                 {"ACC-1005", "Hamza Malik", "0345-6120987", "DHA Ph2 Isl", "DEV-881A", 275000},
                 {"ACC-1006", "Sanaullah Khan", "0312-9098765", "Sat Town Rwp", "DEV-512D", 890000},
                 {"ACC-1007", "Mahnoor Fatima", "0301-1122334", "Blue Area Isl", "DEV-617E", 540000},
                 {"ACC-1008", "Daniyal Qureshi", "0302-2233445", "Gulberg Lhr", "DEV-720F", 410000},
                 {"ACC-1009", "Hira Naveed", "0303-3344556", "Model Town Lhr", "DEV-815G", 230000},
                 {"ACC-1010", "Kamran Javed", "0304-4455667", "Clifton Khi", "DEV-901H", 360000},
                 {"ACC-1011", "Nida Farooq", "0305-5566778", "E-11/2 Isl", "DEV-102J", 185000},
                 {"ACC-1012", "Saad Mehmood", "0306-6677889", "Chaklala Sch3", "DEV-203K", 295000},
                 {"ACC-1013", "Fariha Aslam", "0307-7788990", "I-8/3 Isl", "DEV-304L", 170000},
                 {"ACC-1014", "Taimoor Haider", "0308-8899001", "Peshawar Rd", "DEV-405M", 255000},
                 {"ACC-1015", "Raza Merchant Hub", "0309-9900112", "Saddar Comm", "DEV-506N", 950000},
                 {"ACC-1016", "Shell Holding Co", "0311-1212121", "Ind Zone I-9", "DEV-607P", 1250000}};
        for (int i = 0; i < 16; ++i) {
            Account a;
            a.id = s[i].id;
            a.name = s[i].nm;
            a.phone = s[i].ph;
            a.address = s[i].ad;
            a.deviceId = s[i].dv;
            a.balance = s[i].bal;
            accounts_.put(a.id, a);
            graph_.ensureNode(a.id);
        }
        // Helper: adds one demo transaction (parses its timestamp first).
        auto ptx = [&](const std::string &id, const std::string &fr, const std::string &to, double amt,
                       const std::string &ts) {
            long long ep = 0;
            std::string e;
            if (parseTimestamp(ts, ep, e)) {
                txIds_.put(id, true);
                transactions_.pushBack(Transaction{id, fr, to, amt, ts, ep, false, ""});
            }
        };
        ptx("TX-1001", "ACC-1007", "ACC-1008", 14500, "2026-11-10 09:10:00");
        ptx("TX-1002", "ACC-1008", "ACC-1009", 8200, "2026-11-10 09:25:00");
        ptx("TX-1003", "ACC-1010", "ACC-1011", 21000, "2026-11-10 10:05:00");
        ptx("TX-1004", "ACC-1012", "ACC-1013", 12000, "2026-11-10 10:30:00");
        ptx("TX-2001", "ACC-1001", "ACC-1002", 85000, "2026-11-10 11:15:00");
        ptx("TX-2002", "ACC-1002", "ACC-1003", 84000, "2026-11-10 11:28:00");
        ptx("TX-2003", "ACC-1003", "ACC-1001", 83000, "2026-11-10 11:42:00");
        ptx("TX-3001", "ACC-1004", "ACC-1016", 94000, "2026-11-10 12:00:00");
        ptx("TX-3002", "ACC-1004", "ACC-1015", 97500, "2026-11-10 14:15:00");
        ptx("TX-3003", "ACC-1004", "ACC-1016", 98500, "2026-11-10 16:40:00");
        // Receivers of the fan-out burst by ACC-1006, and senders of the fan-in burst towards ACC-1015.
        const char *fanOutTargets[10] = {"ACC-1007", "ACC-1008", "ACC-1009", "ACC-1010", "ACC-1011",
                                         "ACC-1012", "ACC-1013", "ACC-1014", "ACC-1015", "ACC-1005"};
        const char *fanInSources[10] = {"ACC-1001", "ACC-1002", "ACC-1003", "ACC-1004", "ACC-1005",
                                        "ACC-1007", "ACC-1008", "ACC-1009", "ACC-1010", "ACC-1011"};
        for (int i = 0; i < 10; ++i) {
            std::ostringstream t1, t2;
            t1 << "2026-11-10 17:" << std::setw(2) << std::setfill('0') << (i * 4 + 2) << ":00";
            ptx("TX-400" + std::to_string(i + 1), "ACC-1006", fanOutTargets[i], 15000 + i * 500, t1.str());
            t2 << "2026-11-10 18:" << std::setw(2) << std::setfill('0') << (i * 3 + 5) << ":00";
            ptx("TX-500" + std::to_string(i + 1), fanInSources[i], "ACC-1015", 18000 + i * 400, t2.str());
        }
        ptx("TX-6001", "ACC-1016", "ACC-1005", 120000, "2026-11-10 19:05:00");
        ptx("TX-6002", "ACC-1005", "ACC-1001", 112000, "2026-11-10 19:17:00");
        reanalyzeAll(true);
    }
    // Runs the built-in unit tests (used by "FraudShield --test" and the GUI "Run Unit Tests" button).
    // Each block below tests one part and records pass / fail with a short message.
    static DynArray<TestResult> runAllUnitTests() {
        DynArray<TestResult> res;
        // Helper: stores one test result.
        auto add = [&](const std::string &n, bool ok, const std::string &m) {
            res.pushBack(TestResult{n, ok, m});
        };
        {
            // TEST 1 - DynArray: 50 appends force resizing; removing the first element shifts the rest.
            DynArray<int> a;
            for (int i = 0; i < 50; ++i)
                a.pushBack(i * 2);
            a.removeAt(0);
            add("DynArray (Resize & Remove)", a.size() == 49 && a[0] == 2 && a.back() == 98,
                "50 inserts + removeAt");
        }
        {
            // TEST 2 - HashTable: 40 keys in a tiny table force rehashing; update, lookup and delete are
            // checked.
            HashTable<std::string, int> ht(7);
            for (int i = 0; i < 40; ++i)
                ht.put("K" + std::to_string(i), i);
            ht.put("K5", 999);
            add("HashTable (Rehash & Delete)",
                ht.size() == 40 && *ht.get("K5") == 999 && ht.remove("K10") && !ht.contains("K10"),
                "40 keys + rehash + O(1)");
        }
        {
            // TEST 3 - Deque: add / remove at both ends keeps front and back correct.
            Deque<int> dq;
            dq.pushBack(10);
            dq.pushBack(20);
            dq.pushFront(5);
            bool ok = *dq.front() == 5 && *dq.back() == 20;
            dq.popFront();
            dq.popBack();
            add("Deque (Both Ends)", ok && *dq.front() == 10 && dq.size() == 1, "O(1) front/back ops");
        }
        {
            // TEST 4 - MaxHeap: heap sort returns the numbers from biggest to smallest.
            DynArray<int> v;
            v.pushBack(15);
            v.pushBack(90);
            v.pushBack(40);
            v.pushBack(5);
            struct C {
                bool operator()(int a, int b) const { return a < b; }
            };
            MaxHeap<int, C>::heapSortDescending(v);
            add("MaxHeap & HeapSort", v[0] == 90 && v[1] == 40 && v[2] == 15 && v[3] == 5,
                "Descending O(n log n)");
        }
        {
            // TEST 5 - Queue is first-in-first-out, Stack is last-in-first-out.
            Queue<std::string> q;
            q.enqueue("A1");
            q.enqueue("A2");
            std::string f;
            bool ok = q.dequeue(f) && f == "A1";
            q.pushFront("A1");
            Stack<int> st;
            st.push(1);
            st.push(2);
            int t = 0;
            add("Queue (FIFO) & Stack (LIFO)", ok && *q.front() == "A1" && st.pop(t) && t == 2,
                "Queue FIFO + Stack LIFO");
        }
        {
            // TEST 6 - Input validation: unknown account, self-transfer, negative amount, impossible date (30
            // Feb) and duplicate ID must be rejected; one correct transaction must be accepted.
            FraudEngine e;
            std::string err;
            Account a1;
            a1.id = "A1";
            a1.name = "U1";
            a1.balance = 50000;
            Account a2 = a1;
            a2.id = "A2";
            e.addAccount(a1, err);
            e.addAccount(a2, err);
            bool ok = !e.addTransaction("T1", "A1", "X", 100, "2026-11-10 10:00:00", err) &&
                      !e.addTransaction("T2", "A1", "A1", 100, "2026-11-10 10:00:00", err) &&
                      !e.addTransaction("T3", "A1", "A2", -5, "2026-11-10 10:00:00", err) &&
                      !e.addTransaction("T4", "A1", "A2", 100, "2026-02-30 10:00:00", err) &&
                      e.addTransaction("T5", "A1", "A2", 500, "2026-11-10 10:00:00", err) &&
                      !e.addTransaction("T5", "A1", "A2", 500, "2026-11-10 10:05:00", err);
            add("Input Validation & Edge Cases", ok, "Rejected unknown, self, <=0, bad date, dup ID");
        }
        {
            // TEST 7 - Whole pipeline: the demo data must trigger all six patterns; reviewing an alert and
            // undoing it must restore the same alert and the same queue length.
            FraudEngine e;
            e.generateRealisticDemoDataset();
            const Account *a1 = e.findAccount("ACC-1001"), *a4 = e.findAccount("ACC-1004"),
                          *a6 = e.findAccount("ACC-1006"), *a15 = e.findAccount("ACC-1015"),
                          *a5 = e.findAccount("ACC-1005");
            int pre = e.pendingAlertCount();
            std::string err, rid, fid = e.peekNextAlert() ? e.peekNextAlert()->alertId : "";
            bool ok = a1 && a1->hasCircular && a1->hasLinkedGroup && a4 && a4->hasStructuring && a6 &&
                      a6->hasFanOut && a15 && a15->hasFanIn && a5 && a5->hasRapidPassThrough &&
                      e.reviewNextAlert("CONFIRMED_FRAUD", "ok", err) && e.undoLastReview(rid, err) &&
                      rid == fid && e.pendingAlertCount() == pre;
            add("End-to-End Pipeline & Undo", ok, "All 6 patterns + FIFO Queue + LIFO Undo");
        }
        {
            // TEST 8 - Clean data: one ordinary small transfer must create no suspicious account and no alert.
            FraudEngine c;
            std::string err;
            Account c1;
            c1.id = "C1";
            c1.name = "Clean1";
            c1.balance = 10000;
            Account c2 = c1;
            c2.id = "C2";
            c.addAccount(c1, err);
            c.addAccount(c2, err);
            c.addTransaction("TC1", "C1", "C2", 2500, "2026-11-10 09:00:00", err);
            add("Clean Data (Zero False Positives)",
                c.suspiciousAccountCount() == 0 && c.pendingAlertCount() == 0, "Normal transfer -> 0 alerts");
        }
        return res;
    }
};
} // namespace fs