#pragma once
// FraudShield Backend Engine & Custom Data Structures (C++17, Zero STL Containers)
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace fs {

template <typename T> inline void fsSwap(T& a, T& b) { T t = static_cast<T&&>(a); a = static_cast<T&&>(b); b = static_cast<T&&>(t); }
template <typename T> inline T fsMin(const T& a, const T& b) { return (a < b) ? a : b; }
template <typename T> inline T fsMax(const T& a, const T& b) { return (a > b) ? a : b; }

inline std::string trimStr(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}
inline std::string toLowerStr(std::string s) {
    for (size_t i = 0; i < s.size(); ++i) if (s[i] >= 'A' && s[i] <= 'Z') s[i] = static_cast<char>(s[i] - 'A' + 'a');
    return s;
}
inline std::string sanitizeCsv(const std::string& s) {
    std::string o; o.reserve(s.size());
    for (char c : s) o += (c == ',' ? ';' : (c == '\r' || c == '\n') ? ' ' : c);
    return trimStr(o);
}
inline std::string formatMoney(double amount) {
    std::ostringstream oss; oss << std::fixed << std::setprecision(0) << amount;
    std::string raw = oss.str(), pfx, grp;
    if (!raw.empty() && raw[0] == '-') { pfx = "-"; raw = raw.substr(1); }
    for (int i = static_cast<int>(raw.size()) - 1, c = 0; i >= 0; --i) {
        grp.insert(grp.begin(), raw[static_cast<size_t>(i)]);
        if (++c == 3 && i > 0) { grp.insert(grp.begin(), ','); c = 0; }
    }
    return "Rs. " + pfx + grp;
}

// 1. DynArray<T> - Manual Dynamic Array (2x resizing, O(1) amortized append)
template <typename T>
class DynArray {
    T* data_ = nullptr; int size_ = 0, cap_ = 0;
    void reallocate(int nc) {
        T* nx = new T[nc];
        for (int i = 0; i < size_; ++i) nx[i] = static_cast<T&&>(data_[i]);
        delete[] data_; data_ = nx; cap_ = nc;
    }
public:
    DynArray() = default; ~DynArray() { delete[] data_; }
    DynArray(const DynArray& o) : size_(o.size_), cap_(o.size_) { if (cap_ > 0) { data_ = new T[cap_]; for (int i = 0; i < size_; ++i) data_[i] = o.data_[i]; } }
    DynArray& operator=(const DynArray& o) {
        if (this == &o) return *this;
        T* nx = o.size_ > 0 ? new T[o.size_] : nullptr;
        for (int i = 0; i < o.size_; ++i) nx[i] = o.data_[i];
        delete[] data_; data_ = nx; size_ = cap_ = o.size_; return *this;
    }
    DynArray(DynArray&& o) noexcept : data_(o.data_), size_(o.size_), cap_(o.cap_) { o.data_ = nullptr; o.size_ = o.cap_ = 0; }
    DynArray& operator=(DynArray&& o) noexcept {
        if (this != &o) { delete[] data_; data_ = o.data_; size_ = o.size_; cap_ = o.cap_; o.data_ = nullptr; o.size_ = o.cap_ = 0; }
        return *this;
    }
    void reserve(int mc) { if (mc > cap_) reallocate(mc); }
    void resize(int ns, const T& fv = T()) { if (ns > cap_) reallocate(fsMax(ns, cap_ ? cap_ * 2 : 8)); for (int i = size_; i < ns; ++i) data_[i] = fv; size_ = ns; }
    void pushBack(const T& v) { if (size_ >= cap_) reallocate(cap_ ? cap_ * 2 : 8); data_[size_++] = v; }
    void pushBack(T&& v) { if (size_ >= cap_) reallocate(cap_ ? cap_ * 2 : 8); data_[size_++] = static_cast<T&&>(v); }
    void popBack() { if (size_ > 0) --size_; }
    void removeAt(int idx) { for (int i = idx; i >= 0 && i < size_ - 1; ++i) data_[i] = static_cast<T&&>(data_[i + 1]); if (idx >= 0 && idx < size_) --size_; }
    void clear() { size_ = 0; }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
    T& operator[](int i) { return data_[i]; }
    const T& operator[](int i) const { return data_[i]; }
    T& back() { return data_[size_ - 1]; }
    const T& back() const { return data_[size_ - 1]; }
    bool containsValue(const T& v) const { for (int i = 0; i < size_; ++i) if (data_[i] == v) return true; return false; }
};

inline DynArray<std::string> splitCsvLine(const std::string& line) {
    DynArray<std::string> parts; std::string cur;
    for (char c : line) { if (c == ',') { parts.pushBack(trimStr(cur)); cur.clear(); } else cur += c; }
    parts.pushBack(trimStr(cur)); return parts;
}

// 2. Deque<T> - Doubly-Linked Deque (O(1) ends) for Sliding Windows
template <typename T>
class Deque {
    struct Node { T value; Node* prev = nullptr; Node* next = nullptr; explicit Node(const T& v) : value(v) {} };
    Node* head_ = nullptr; Node* tail_ = nullptr; int size_ = 0;
    void copyFrom(const Deque& o) { for (Node* c = o.head_; c; c = c->next) pushBack(c->value); }
public:
    Deque() = default; ~Deque() { clear(); }
    Deque(const Deque& o) { copyFrom(o); }
    Deque& operator=(const Deque& o) { if (this != &o) { clear(); copyFrom(o); } return *this; }
    Deque(Deque&& o) noexcept : head_(o.head_), tail_(o.tail_), size_(o.size_) { o.head_ = o.tail_ = nullptr; o.size_ = 0; }
    Deque& operator=(Deque&& o) noexcept { if (this != &o) { clear(); head_ = o.head_; tail_ = o.tail_; size_ = o.size_; o.head_ = o.tail_ = nullptr; o.size_ = 0; } return *this; }
    void pushFront(const T& v) { Node* n = new Node(v); n->next = head_; if (head_) head_->prev = n; else tail_ = n; head_ = n; ++size_; }
    void pushBack(const T& v) { Node* n = new Node(v); n->prev = tail_; if (tail_) tail_->next = n; else head_ = n; tail_ = n; ++size_; }
    bool popFront() { if (!head_) return false; Node* d = head_; head_ = d->next; if (head_) head_->prev = nullptr; else tail_ = nullptr; delete d; --size_; return true; }
    bool popBack() { if (!tail_) return false; Node* d = tail_; tail_ = d->prev; if (tail_) tail_->next = nullptr; else head_ = nullptr; delete d; --size_; return true; }
    const T* front() const { return head_ ? &head_->value : nullptr; }
    const T* back() const { return tail_ ? &tail_->value : nullptr; }
    bool empty() const { return size_ == 0; }
    int size() const { return size_; }
    void clear() { while (head_) { Node* d = head_; head_ = d->next; delete d; } tail_ = nullptr; size_ = 0; }
    DynArray<T> toArray() const { DynArray<T> a; a.reserve(size_); for (Node* c = head_; c; c = c->next) a.pushBack(c->value); return a; }
};

// 3. Stack<T> (LIFO, O(1)) & 4. Queue<T> (FIFO, O(1)) built on custom DynArray/Deque
template <typename T>
class Stack {
    DynArray<T> buf_;
public:
    void push(const T& v) { buf_.pushBack(v); }
    bool pop(T& out) { if (buf_.empty()) return false; out = buf_.back(); buf_.popBack(); return true; }
    bool pop() { if (buf_.empty()) return false; buf_.popBack(); return true; }
    const T* peek() const { return buf_.empty() ? nullptr : &buf_.back(); }
    bool empty() const { return buf_.empty(); }
    int size() const { return buf_.size(); }
    void clear() { buf_.clear(); }
};

template <typename T>
class Queue {
    Deque<T> dq_;
public:
    void enqueue(const T& v) { dq_.pushBack(v); }
    void pushFront(const T& v) { dq_.pushFront(v); }
    bool dequeue(T& out) { if (dq_.empty()) return false; out = *dq_.front(); dq_.popFront(); return true; }
    const T* front() const { return dq_.front(); }
    bool empty() const { return dq_.empty(); }
    int size() const { return dq_.size(); }
    void clear() { dq_.clear(); }
    DynArray<T> toArray() const { return dq_.toArray(); }
};

// 5. HashTable<K, V> - Chained Hash Table + Dynamic Rehashing (O(1) avg lookup)
inline uint64_t fsHashKey(const std::string& k) { uint64_t h = 14695981039346656037ULL; for (unsigned char c : k) { h ^= c; h *= 1099511628211ULL; } return h; }
inline uint64_t fsHashKey(int k) { uint64_t x = static_cast<uint64_t>(k); x = ((x >> 16) ^ x) * 0x45d9f3bULL; return ((x >> 16) ^ x) * 0x45d9f3bULL >> 16 ^ x; }

template <typename K, typename V>
class HashTable {
    struct Entry { K key; V value; Entry* next; Entry(const K& k, const V& v, Entry* n) : key(k), value(v), next(n) {} };
    Entry** buckets_ = nullptr; int bCount_ = 0, count_ = 0;
    void init(int n) { bCount_ = n; buckets_ = new Entry*[bCount_](); count_ = 0; }
    int idxOf(const K& k, int m) const { return static_cast<int>(fsHashKey(k) % static_cast<uint64_t>(m)); }
    void rehash(int nb) {
        Entry** nxt = new Entry*[nb]();
        for (int i = 0; i < bCount_; ++i) for (Entry* c = buckets_[i]; c;) { Entry* n = c->next; int b = idxOf(c->key, nb); c->next = nxt[b]; nxt[b] = c; c = n; }
        delete[] buckets_; buckets_ = nxt; bCount_ = nb;
    }
    void copyFrom(const HashTable& o) { init(o.bCount_ ? o.bCount_ : 31); for (int i = 0; i < o.bCount_; ++i) for (Entry* c = o.buckets_[i]; c; c = c->next) put(c->key, c->value); }
public:
    explicit HashTable(int initB = 31) { init(initB < 7 ? 7 : initB); }
    ~HashTable() { clear(); delete[] buckets_; }
    HashTable(const HashTable& o) { copyFrom(o); }
    HashTable& operator=(const HashTable& o) { if (this != &o) { clear(); delete[] buckets_; copyFrom(o); } return *this; }
    HashTable(HashTable&& o) noexcept : buckets_(o.buckets_), bCount_(o.bCount_), count_(o.count_) { o.buckets_ = nullptr; o.bCount_ = o.count_ = 0; }
    HashTable& operator=(HashTable&& o) noexcept { if (this != &o) { clear(); delete[] buckets_; buckets_ = o.buckets_; bCount_ = o.bCount_; count_ = o.count_; o.buckets_ = nullptr; o.bCount_ = o.count_ = 0; } return *this; }
    void put(const K& k, const V& v) {
        if (!buckets_) init(31);
        if ((count_ + 1) * 4 > bCount_ * 3) rehash(bCount_ * 2 + 1);
        int b = idxOf(k, bCount_);
        for (Entry* c = buckets_[b]; c; c = c->next) if (c->key == k) { c->value = v; return; }
        buckets_[b] = new Entry(k, v, buckets_[b]); ++count_;
    }
    V* get(const K& k) { if (!buckets_) return nullptr; for (Entry* c = buckets_[idxOf(k, bCount_)]; c; c = c->next) if (c->key == k) return &c->value; return nullptr; }
    const V* get(const K& k) const { if (!buckets_) return nullptr; for (Entry* c = buckets_[idxOf(k, bCount_)]; c; c = c->next) if (c->key == k) return &c->value; return nullptr; }
    bool contains(const K& k) const { return get(k) != nullptr; }
    bool remove(const K& k) {
        if (!buckets_) return false;
        int b = idxOf(k, bCount_); Entry* p = nullptr;
        for (Entry* c = buckets_[b]; c; p = c, c = c->next) if (c->key == k) { if (p) p->next = c->next; else buckets_[b] = c->next; delete c; --count_; return true; }
        return false;
    }
    void clear() { if (!buckets_) return; for (int i = 0; i < bCount_; ++i) while (buckets_[i]) { Entry* d = buckets_[i]; buckets_[i] = d->next; delete d; } count_ = 0; }
    int size() const { return count_; }
    bool empty() const { return count_ == 0; }
    DynArray<K> keys() const { DynArray<K> o; o.reserve(count_); for (int i = 0; i < bCount_; ++i) for (Entry* c = buckets_[i]; c; c = c->next) o.pushBack(c->key); return o; }
    DynArray<V> values() const { DynArray<V> o; o.reserve(count_); for (int i = 0; i < bCount_; ++i) for (Entry* c = buckets_[i]; c; c = c->next) o.pushBack(c->value); return o; }
};

// 6. MaxHeap<T, LessCmp> & HeapSort (O(log n) / O(n log n))
template <typename T, typename LessCmp>
class MaxHeap {
    DynArray<T> data_; LessCmp less_;
    static void siftDown(DynArray<T>& a, int n, int i, const LessCmp& cmp) {
        while (true) {
            int lg = i, l = 2 * i + 1, r = 2 * i + 2;
            if (l < n && cmp(a[lg], a[l])) lg = l;
            if (r < n && cmp(a[lg], a[r])) lg = r;
            if (lg == i) break;
            fsSwap(a[i], a[lg]); i = lg;
        }
    }
public:
    void insert(const T& v) { data_.pushBack(v); for (int i = data_.size() - 1; i > 0;) { int p = (i - 1) / 2; if (less_(data_[p], data_[i])) { fsSwap(data_[p], data_[i]); i = p; } else break; } }
    bool extractMax(T& out) { if (data_.empty()) return false; out = data_[0]; data_[0] = data_.back(); data_.popBack(); if (!data_.empty()) siftDown(data_, data_.size(), 0, less_); return true; }
    static void heapSortDescending(DynArray<T>& a) {
        int n = a.size(); if (n <= 1) return; LessCmp cmp;
        for (int i = n / 2 - 1; i >= 0; --i) siftDown(a, n, i, cmp);
        DynArray<T> out; out.reserve(n);
        for (int hs = n; hs > 0;) { out.pushBack(a[0]); a[0] = a[--hs]; if (hs > 0) siftDown(a, hs, 0, cmp); }
        a = static_cast<DynArray<T>&&>(out);
    }
    static void heapSortAscending(DynArray<T>& a) {
        int n = a.size(); if (n <= 1) return; LessCmp cmp;
        for (int i = n / 2 - 1; i >= 0; --i) siftDown(a, n, i, cmp);
        for (int i = n - 1; i > 0; --i) { fsSwap(a[0], a[i]); siftDown(a, i, 0, cmp); }
    }
};

// Domain Models
struct FraudConfig {
    double reportingLimit = 100000.0, structuringMinPct = 90.0, structuringMaxPct = 99.0, rapidPassMinAmount = 50000.0, rapidPassRatioPct = 85.0;
    int structuringMinCount = 3, structuringWindowHours = 24, fanOutThreshold = 5, fanInThreshold = 5, fanWindowMinutes = 60, rapidPassWindowMinutes = 60;
    int pointsCircular = 15, pointsFan = 25, pointsStructuring = 40, pointsLinkedGroup = 15, pointsRapidPass = 15, highRiskThreshold = 70, mediumRiskThreshold = 40, pointsReceiver = 10;
};
struct WindowTx { std::string txId, counterpartyId; double amount = 0.0; long long epochSec = 0; };
struct Account {
    std::string id, name, phone, address, deviceId; double balance = 0.0; bool isFrozen = false;
    bool hasCircular = false, hasFanOut = false, hasFanIn = false, hasStructuring = false, hasLinkedGroup = false, hasRapidPassThrough = false, hasSuspiciousReceipt = false;
    int riskScore = 0, linkedGroupId = -1; std::string riskLevel = "LOW";
    Deque<WindowTx> outWindow1h, inWindow1h, structWindow24h;
    void resetRiskSignals() {
        hasCircular = hasFanOut = hasFanIn = hasStructuring = hasLinkedGroup = hasRapidPassThrough = hasSuspiciousReceipt = false;
        riskScore = 0; linkedGroupId = -1; riskLevel = "LOW"; outWindow1h.clear(); inWindow1h.clear(); structWindow24h.clear();
    }
};
struct AccountRiskLess { bool operator()(const Account& a, const Account& b) const { return a.riskScore != b.riskScore ? a.riskScore < b.riskScore : a.id > b.id; } };
struct Transaction { std::string txId, fromId, toId; double amount = 0.0; std::string timestampStr; long long epochSec = 0; bool isCycleEdge = false; std::string flagSummary; };
struct TxTimeLess { bool operator()(const Transaction& a, const Transaction& b) const { return a.epochSec != b.epochSec ? a.epochSec < b.epochSec : a.txId < b.txId; } };
struct GraphEdge { std::string txId; int fromIdx = -1, toIdx = -1; std::string fromId, toId; double amount = 0.0; bool isCycleEdge = false; };

// 7. TransactionGraph - Weighted Directed Adjacency List (O(1) addEdge)
class TransactionGraph {
    HashTable<std::string, int> idToIdx_; DynArray<std::string> idxToId_; DynArray<DynArray<GraphEdge>> adjOut_; int edgeCount_ = 0;
public:
    int ensureNode(const std::string& id) {
        if (int* ex = idToIdx_.get(id)) return *ex;
        int idx = idxToId_.size(); idToIdx_.put(id, idx); idxToId_.pushBack(id); adjOut_.pushBack(DynArray<GraphEdge>()); return idx;
    }
    int getNodeIndex(const std::string& id) const { const int* p = idToIdx_.get(id); return p ? *p : -1; }
    std::string getNodeId(int i) const { return (i >= 0 && i < idxToId_.size()) ? idxToId_[i] : ""; }
    bool addEdge(const Transaction& tx) {
        int u = getNodeIndex(tx.fromId), v = getNodeIndex(tx.toId); if (u < 0 || v < 0) return false;
        adjOut_[u].pushBack(GraphEdge{tx.txId, u, v, tx.fromId, tx.toId, tx.amount, tx.isCycleEdge}); ++edgeCount_; return true;
    }
    void markEdgeAsCycle(const std::string& txId) { for (int u = 0; u < adjOut_.size(); ++u) for (int j = 0; j < adjOut_[u].size(); ++j) if (adjOut_[u][j].txId == txId) adjOut_[u][j].isCycleEdge = true; }
    const DynArray<GraphEdge>& outEdges(int u) const { return adjOut_[u]; }
    int vertexCount() const { return idxToId_.size(); }
    void clear() { idToIdx_.clear(); idxToId_.clear(); adjOut_.clear(); edgeCount_ = 0; }
    DynArray<GraphEdge> allEdges() const {
        DynArray<GraphEdge> o; o.reserve(edgeCount_);
        for (int u = 0; u < adjOut_.size(); ++u) for (int j = 0; j < adjOut_[u].size(); ++j) o.pushBack(adjOut_[u][j]);
        return o;
    }
};

struct DetectedPattern { std::string patternId, type, primaryAccountId, description; DynArray<std::string> involvedAccounts; std::string timestampStr; int points = 0; };
struct LinkedGroup { int groupId = 0; DynArray<std::string> accountIds, sharedAttributes; bool isRisky = false; };
struct Alert { std::string alertId, accountId, patternType, severity, details, timestampStr, status = "PENDING", investigatorNote; };
struct UndoAction { Alert previousAlert; bool previousAccountFrozen = false; std::string actionTaken; };
struct TestResult { std::string name; bool passed = false; std::string message; };

inline bool parseTimestamp(const std::string& str, long long& outEpoch, std::string& outErr) {
    std::string s = trimStr(str);
    if (s.size() != 19 || s[4] != '-' || s[7] != '-' || (s[10] != ' ' && s[10] != 'T') || s[13] != ':' || s[16] != ':') { outErr = "Must be YYYY-MM-DD HH:MM:SS"; return false; }
    auto pd = [&](int pos, int len, int& v) { v = 0; for (int i = 0; i < len; ++i) { char c = s[static_cast<size_t>(pos + i)]; if (c < '0' || c > '9') return false; v = v * 10 + (c - '0'); } return true; };
    int Y, M, D, h, m, sec;
    if (!pd(0,4,Y) || !pd(5,2,M) || !pd(8,2,D) || !pd(11,2,h) || !pd(14,2,m) || !pd(17,2,sec)) { outErr = "Non-numeric date"; return false; }
    if (Y < 1970 || Y > 2100 || M < 1 || M > 12 || D < 1 || D > 31 || h > 23 || m > 59 || sec > 59) { outErr = "Date/time out of range"; return false; }
    int md[] = {31, 28 + ((Y % 4 == 0 && Y % 100 != 0) || Y % 400 == 0), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (D > md[M - 1]) { outErr = "Invalid day for month"; return false; }
    int y = Y - (M <= 2 ? 1 : 0), era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    int doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    outEpoch = (static_cast<long long>(era) * 146097LL + doe - 719468LL) * 86400LL + h * 3600LL + m * 60LL + sec;
    return true;
}

// Core 5-Stage Fraud Detection Engine
class FraudEngine {
    FraudConfig config_;
    HashTable<std::string, Account> accounts_; HashTable<std::string, bool> txIds_, seenAlerts_, seenPatterns_;
    DynArray<Transaction> transactions_; TransactionGraph graph_;
    DynArray<DetectedPattern> patterns_; DynArray<LinkedGroup> linkedGroups_;
    Queue<Alert> alertQueue_; DynArray<Alert> reviewedAlerts_; Stack<UndoAction> undoStack_;
    int nextAlertSeq_ = 1, nextPatternSeq_ = 1; std::string configPath_ = "fraudshield_config.txt";

    void addFlag(Transaction& tx, const std::string& f) { if (tx.flagSummary.find(f) == std::string::npos) { if (!tx.flagSummary.empty()) tx.flagSummary += "; "; tx.flagSummary += f; } }
    void addPatternAndAlert(const std::string& pKey, const std::string& type, const std::string& accId, const std::string& desc, const DynArray<std::string>& inv, const std::string& ts, int pts) {
        if (seenPatterns_.contains(pKey)) return;
        seenPatterns_.put(pKey, true);
        patterns_.pushBack(DetectedPattern{"PAT-" + std::to_string(nextPatternSeq_++), type, accId, desc, inv, ts, pts});
        if (!seenAlerts_.contains(accId + "|" + type)) {
            seenAlerts_.put(accId + "|" + type, true);
            alertQueue_.enqueue(Alert{"ALT-" + std::to_string(nextAlertSeq_++), accId, type, pts >= 40 ? "HIGH" : (pts >= 25 ? "MEDIUM" : "LOW"), desc, ts, "PENDING", ""});
        }
    }
    void detectCyclesFromEdge(int startU, int targetV, const std::string& ts) {
        int n = graph_.vertexCount(); if (n <= 0 || startU < 0 || targetV < 0 || startU == targetV) return;
        DynArray<int> vis, par; vis.resize(n, 0); par.resize(n, -1); DynArray<std::string> parTx; parTx.resize(n, "");
        Stack<int> dfs; dfs.push(targetV); vis[targetV] = 1; bool found = false;
        for (int c; dfs.pop(c);) {
            if (c == startU) { found = true; break; }
            const DynArray<GraphEdge>& es = graph_.outEdges(c);
            for (int i = 0; i < es.size(); ++i) if (!vis[es[i].toIdx]) { vis[es[i].toIdx] = 1; par[es[i].toIdx] = c; parTx[es[i].toIdx] = es[i].txId; dfs.push(es[i].toIdx); }
        }
        if (!found) return;
        Stack<std::string> pathSt; DynArray<std::string> cycNodes, cycTxs;
        const DynArray<GraphEdge>& ue = graph_.outEdges(startU);
        for (int i = ue.size() - 1; i >= 0; --i) if (ue[i].toIdx == targetV) { cycTxs.pushBack(ue[i].txId); break; }
        for (int c = startU; c != -1 && c != targetV; c = par[c]) { pathSt.push(graph_.getNodeId(c)); if (!parTx[c].empty()) cycTxs.pushBack(parTx[c]); }
        pathSt.push(graph_.getNodeId(targetV)); pathSt.push(graph_.getNodeId(startU));
        for (std::string s; pathSt.pop(s);) cycNodes.pushBack(s);
        int body = cycNodes.size() - 1; if (body < 2) return;
        int mp = 0; for (int i = 1; i < body; ++i) if (cycNodes[i] < cycNodes[mp]) mp = i;
        std::string sig = "CYCLE:"; for (int k = 0; k < body; ++k) sig += (k ? "->" : "") + cycNodes[(mp + k) % body];
        for (int i = 0; i < cycTxs.size(); ++i) {
            graph_.markEdgeAsCycle(cycTxs[i]);
            for (int t = 0; t < transactions_.size(); ++t) if (transactions_[t].txId == cycTxs[i]) { transactions_[t].isCycleEdge = true; addFlag(transactions_[t], "Circular Transfer"); }
        }
        std::string pStr; for (int i = 0; i < cycNodes.size(); ++i) { pStr += (i ? " -> " : "") + cycNodes[i]; if (Account* a = accounts_.get(cycNodes[i])) a->hasCircular = true; }
        addPatternAndAlert(sig, "Circular Transfer", graph_.getNodeId(startU), "Circular loop: " + pStr, cycNodes, ts, config_.pointsCircular);
    }
    void processSlidingWindows(Transaction& tx) {
        Account* s = accounts_.get(tx.fromId), * r = accounts_.get(tx.toId); if (!s || !r) return;
        long long fw = config_.fanWindowMinutes * 60LL, sw = config_.structuringWindowHours * 3600LL, rw = config_.rapidPassWindowMinutes * 60LL;
        auto trimPush = [](Deque<WindowTx>& dq, const WindowTx& item, long long win) {
            while (!dq.empty() && (item.epochSec - dq.front()->epochSec) > win) dq.popFront();
            dq.pushBack(item);
        };
        trimPush(s->outWindow1h, WindowTx{tx.txId, tx.toId, tx.amount, tx.epochSec}, fw);
        HashTable<std::string, bool> uRec(31); DynArray<WindowTx> ol = s->outWindow1h.toArray();
        for (int i = 0; i < ol.size(); ++i) uRec.put(ol[i].counterpartyId, true);
        if (uRec.size() >= config_.fanOutThreshold) {
            for (int i = 0; i < ol.size(); ++i) if (Account* ra = accounts_.get(ol[i].counterpartyId)) ra->hasSuspiciousReceipt = true;
            s->hasFanOut = true; addFlag(tx, "Fan-Out"); DynArray<std::string> inv = uRec.keys(); inv.pushBack(s->id);
            addPatternAndAlert("FANOUT:" + s->id, "Fan-Out", s->id, s->id + " paid " + std::to_string(uRec.size()) + " accounts in " + std::to_string(config_.fanWindowMinutes) + "m", inv, tx.timestampStr, config_.pointsFan);
        }
        trimPush(r->inWindow1h, WindowTx{tx.txId, tx.fromId, tx.amount, tx.epochSec}, fw);
        HashTable<std::string, bool> uSnd(31); DynArray<WindowTx> il = r->inWindow1h.toArray();
        for (int i = 0; i < il.size(); ++i) uSnd.put(il[i].counterpartyId, true);
        if (uSnd.size() >= config_.fanInThreshold) {
            r->hasFanIn = true; addFlag(tx, "Fan-In"); DynArray<std::string> inv = uSnd.keys(); inv.pushBack(r->id);
            addPatternAndAlert("FANIN:" + r->id, "Fan-In", r->id, r->id + " received from " + std::to_string(uSnd.size()) + " accounts in " + std::to_string(config_.fanWindowMinutes) + "m", inv, tx.timestampStr, config_.pointsFan);
        }
        trimPush(s->structWindow24h, WindowTx{tx.txId, tx.toId, tx.amount, tx.epochSec}, sw);
        double lo = config_.reportingLimit * (config_.structuringMinPct / 100.0), hi = config_.reportingLimit * (config_.structuringMaxPct / 100.0);
        DynArray<WindowTx> sl = s->structWindow24h.toArray(); int nCnt = 0; double nSum = 0.0;
        for (int i = 0; i < sl.size(); ++i) if (sl[i].amount >= lo && sl[i].amount <= hi) { ++nCnt; nSum += sl[i].amount; }
        if (nCnt >= config_.structuringMinCount) {
            for (int i = 0; i < sl.size(); ++i) if (sl[i].amount >= lo && sl[i].amount <= hi) if (Account* ra = accounts_.get(sl[i].counterpartyId)) ra->hasSuspiciousReceipt = true;
            s->hasStructuring = true; addFlag(tx, "Structuring"); DynArray<std::string> inv; inv.pushBack(s->id);
            addPatternAndAlert("STRUCT:" + s->id, "Structuring", s->id, s->id + " made " + std::to_string(nCnt) + " transfers (" + formatMoney(nSum) + ") near " + formatMoney(config_.reportingLimit), inv, tx.timestampStr, config_.pointsStructuring);
        }
        DynArray<WindowTx> rin = s->inWindow1h.toArray(); double inTot = 0.0; std::string src;
        for (int i = 0; i < rin.size(); ++i) if (tx.epochSec - rin[i].epochSec >= 0 && tx.epochSec - rin[i].epochSec <= rw) { inTot += rin[i].amount; if (src.empty()) src = rin[i].counterpartyId; }
        if (inTot >= config_.rapidPassMinAmount && tx.amount >= inTot * (config_.rapidPassRatioPct / 100.0)) {
            r->hasSuspiciousReceipt = true; s->hasRapidPassThrough = true; addFlag(tx, "Rapid Pass-Through"); DynArray<std::string> inv; if (!src.empty()) inv.pushBack(src); inv.pushBack(s->id); inv.pushBack(tx.toId);
            addPatternAndAlert("PASS:" + s->id, "Rapid Pass-Through", s->id, s->id + " received " + formatMoney(inTot) + " and forwarded " + formatMoney(tx.amount) + " to " + tx.toId, inv, tx.timestampStr, config_.pointsRapidPass);
        }
    }
    void detectLinkedGroups() {
        linkedGroups_.clear(); DynArray<std::string> ids = accounts_.keys(); int n = ids.size(); if (n == 0) return;
        HashTable<std::string, DynArray<int>> pm(n * 2 + 7), am(n * 2 + 7), dm(n * 2 + 7);
        auto addAt = [](HashTable<std::string, DynArray<int>>& t, const std::string& v, int idx) {
            std::string k = toLowerStr(trimStr(v)); if (k.empty() || k == "-" || k == "n/a") return;
            if (DynArray<int>* l = t.get(k)) l->pushBack(idx); else { DynArray<int> a; a.pushBack(idx); t.put(k, a); }
        };
        for (int i = 0; i < n; ++i) if (const Account* a = accounts_.get(ids[i])) { addAt(pm, a->phone, i); addAt(am, a->address, i); addAt(dm, a->deviceId, i); }
        DynArray<DynArray<int>> adj; adj.resize(n);
        auto conn = [&](const HashTable<std::string, DynArray<int>>& tbl) {
            DynArray<DynArray<int>> gs = tbl.values();
            for (int g = 0; g < gs.size(); ++g) for (int i = 0; i < gs[g].size(); ++i) for (int j = i + 1; j < gs[g].size(); ++j) {
                int u = gs[g][i], v = gs[g][j]; if (!adj[u].containsValue(v)) adj[u].pushBack(v); if (!adj[v].containsValue(u)) adj[v].pushBack(u);
            }
        };
        conn(pm); conn(am); conn(dm);
        DynArray<int> vis; vis.resize(n, 0); int gSeq = 1;
        for (int i = 0; i < n; ++i) {
            if (vis[i] || adj[i].empty()) continue;
            LinkedGroup lg; lg.groupId = gSeq++; Stack<int> dfs; dfs.push(i); vis[i] = 1; DynArray<int> comp;
            for (int u; dfs.pop(u);) { comp.pushBack(u); lg.accountIds.pushBack(ids[u]); for (int k = 0; k < adj[u].size(); ++k) if (!vis[adj[u][k]]) { vis[adj[u][k]] = 1; dfs.push(adj[u][k]); } }
            if (lg.accountIds.size() < 2) continue;
            HashTable<std::string, int> pc(13), ac(13), dc(13); bool otherSig = false, sDev = false, sPhn = false, dummy = false;
            auto inc = [](HashTable<std::string, int>& t, const std::string& r) { std::string k = trimStr(r); if (!k.empty() && k != "-") { int* p = t.get(k); t.put(k, p ? *p + 1 : 1); } };
            for (int c = 0; c < comp.size(); ++c) if (const Account* a = accounts_.get(ids[comp[c]])) {
                if (a->hasCircular || a->hasFanOut || a->hasFanIn || a->hasStructuring || a->hasRapidPassThrough) otherSig = true;
                inc(pc, a->phone); inc(ac, a->address); inc(dc, a->deviceId);
            }
            auto col = [&](const HashTable<std::string, int>& t, const std::string& px, bool& fl) {
                DynArray<std::string> ks = t.keys(); for (int k = 0; k < ks.size(); ++k) if (*t.get(ks[k]) >= 2) { fl = true; lg.sharedAttributes.pushBack(px + ks[k]); }
            };
            col(pc, "Phone: ", sPhn); col(ac, "Address: ", dummy); col(dc, "Device: ", sDev);
            lg.isRisky = (lg.accountIds.size() >= 3) || sDev || sPhn || otherSig;
            for (int c = 0; c < comp.size(); ++c) if (Account* a = accounts_.get(ids[comp[c]])) { a->linkedGroupId = lg.groupId; if (lg.isRisky) a->hasLinkedGroup = true; }
            if (lg.isRisky) {
                std::string atS, acS; for (int s = 0; s < lg.sharedAttributes.size(); ++s) atS += (s ? ", " : "") + lg.sharedAttributes[s];
                for (int a = 0; a < lg.accountIds.size(); ++a) acS += (a ? ", " : "") + lg.accountIds[a];
                addPatternAndAlert("LINKED:" + std::to_string(lg.groupId), "Linked Group", lg.accountIds[0], "Group #" + std::to_string(lg.groupId) + " (" + acS + ") [" + atS + "]", lg.accountIds, transactions_.empty() ? "2026-11-01 00:00:00" : transactions_.back().timestampStr, config_.pointsLinkedGroup);
            }
            linkedGroups_.pushBack(lg);
        }
    }
    void recomputeRiskScores() {
        DynArray<std::string> ids = accounts_.keys();
        for (int i = 0; i < ids.size(); ++i) if (Account* a = accounts_.get(ids[i])) {
            int sc = (a->hasCircular ? config_.pointsCircular : 0) + ((a->hasFanOut || a->hasFanIn) ? config_.pointsFan : 0) + (a->hasStructuring ? config_.pointsStructuring : 0) + (a->hasLinkedGroup ? config_.pointsLinkedGroup : 0) + (a->hasRapidPassThrough ? config_.pointsRapidPass : 0) + (a->hasSuspiciousReceipt ? config_.pointsReceiver : 0);
            a->riskScore = fsMin(100, sc);
            a->riskLevel = a->riskScore > config_.highRiskThreshold ? "HIGH" : (a->riskScore >= config_.mediumRiskThreshold ? "MEDIUM" : "LOW");
        }
    }
public:
    const FraudConfig& config() const { return config_; }
    void setConfig(const FraudConfig& c) { config_ = c; reanalyzeAll(false); }
    bool loadConfig(const std::string& path = "fraudshield_config.txt") {
        configPath_ = path; std::ifstream fin(path); if (!fin.is_open()) return false;
        for (std::string line; std::getline(fin, line);) {
            line = trimStr(line); if (line.empty() || line[0] == '#') continue;
            size_t eq = line.find('='); if (eq == std::string::npos) continue;
            std::string k = trimStr(line.substr(0, eq)), v = trimStr(line.substr(eq + 1));
            try {
                if (k == "reporting_limit") config_.reportingLimit = std::stod(v); else if (k == "structuring_min_pct") config_.structuringMinPct = std::stod(v);
                else if (k == "structuring_max_pct") config_.structuringMaxPct = std::stod(v); else if (k == "structuring_min_count") config_.structuringMinCount = std::stoi(v);
                else if (k == "structuring_window_hours") config_.structuringWindowHours = std::stoi(v); else if (k == "fan_out_threshold") config_.fanOutThreshold = std::stoi(v);
                else if (k == "fan_in_threshold") config_.fanInThreshold = std::stoi(v); else if (k == "fan_window_minutes") config_.fanWindowMinutes = std::stoi(v);
                else if (k == "rapid_passthrough_window_minutes") config_.rapidPassWindowMinutes = std::stoi(v); else if (k == "rapid_passthrough_min_amount") config_.rapidPassMinAmount = std::stod(v);
                else if (k == "rapid_passthrough_ratio_pct") config_.rapidPassRatioPct = std::stod(v); else if (k == "points_circular") config_.pointsCircular = std::stoi(v);
                else if (k == "points_fan") config_.pointsFan = std::stoi(v); else if (k == "points_structuring") config_.pointsStructuring = std::stoi(v);
                else if (k == "points_receiver") config_.pointsReceiver = std::stoi(v); else if (k == "points_linked_group") config_.pointsLinkedGroup = std::stoi(v); else if (k == "points_rapid_passthrough") config_.pointsRapidPass = std::stoi(v);
                else if (k == "high_risk_threshold") config_.highRiskThreshold = std::stoi(v); else if (k == "medium_risk_threshold") config_.mediumRiskThreshold = std::stoi(v);
            } catch (...) {}
        }
        return true;
    }
    bool saveConfig(const std::string& path = "") const {
        std::ofstream f(path.empty() ? configPath_ : path); if (!f.is_open()) return false;
        f << "# FraudShield Config\nreporting_limit=" << std::fixed << std::setprecision(0) << config_.reportingLimit << "\nstructuring_min_pct=" << config_.structuringMinPct << "\nstructuring_max_pct=" << config_.structuringMaxPct
          << "\nstructuring_min_count=" << config_.structuringMinCount << "\nstructuring_window_hours=" << config_.structuringWindowHours << "\nfan_out_threshold=" << config_.fanOutThreshold << "\nfan_in_threshold=" << config_.fanInThreshold
          << "\nfan_window_minutes=" << config_.fanWindowMinutes << "\nrapid_passthrough_window_minutes=" << config_.rapidPassWindowMinutes << "\nrapid_passthrough_min_amount=" << config_.rapidPassMinAmount
          << "\nrapid_passthrough_ratio_pct=" << config_.rapidPassRatioPct << "\npoints_circular=" << config_.pointsCircular << "\npoints_fan=" << config_.pointsFan << "\npoints_structuring=" << config_.pointsStructuring
          << "\npoints_receiver=" << config_.pointsReceiver << "\npoints_linked_group=" << config_.pointsLinkedGroup << "\npoints_rapid_passthrough=" << config_.pointsRapidPass << "\nhigh_risk_threshold=" << config_.highRiskThreshold << "\nmedium_risk_threshold=" << config_.mediumRiskThreshold << "\n";
        return true;
    }
    bool addAccount(const Account& in, std::string& err) {
        Account a = in; a.id = trimStr(a.id); a.name = sanitizeCsv(a.name); a.phone = sanitizeCsv(a.phone); a.address = sanitizeCsv(a.address); a.deviceId = sanitizeCsv(a.deviceId);
        if (a.id.empty() || a.name.empty()) { err = "ID and Name required."; return false; }
        if (accounts_.contains(a.id)) { err = "Account ID exists."; return false; }
        if (a.balance < 0.0) { err = "Negative balance."; return false; }
        a.resetRiskSignals(); accounts_.put(a.id, a); graph_.ensureNode(a.id); reanalyzeAll(false); return true;
    }
    bool updateAccount(const Account& in, std::string& err) {
        Account* ex = accounts_.get(trimStr(in.id)); if (!ex) { err = "Account not found."; return false; }
        if (trimStr(in.name).empty() || in.balance < 0.0) { err = "Invalid name or balance."; return false; }
        ex->name = sanitizeCsv(in.name); ex->phone = sanitizeCsv(in.phone); ex->address = sanitizeCsv(in.address); ex->deviceId = sanitizeCsv(in.deviceId);
        ex->balance = in.balance; ex->isFrozen = in.isFrozen; reanalyzeAll(false); return true;
    }
    bool deleteAccount(const std::string& accId, std::string& err) {
        std::string id = trimStr(accId); if (!accounts_.remove(id)) { err = "Account not found."; return false; }
        DynArray<Transaction> kept; txIds_.clear();
        for (int i = 0; i < transactions_.size(); ++i) if (transactions_[i].fromId != id && transactions_[i].toId != id) { kept.pushBack(transactions_[i]); txIds_.put(transactions_[i].txId, true); }
        transactions_ = static_cast<DynArray<Transaction>&&>(kept); reanalyzeAll(true); return true;
    }
    const Account* findAccount(const std::string& id) const { return accounts_.get(trimStr(id)); }
    bool addTransaction(const std::string& txIdIn, const std::string& fIn, const std::string& tIn, double amt, const std::string& tsIn, std::string& err) {
        std::string txId = trimStr(txIdIn), fId = trimStr(fIn), tId = trimStr(tIn), ts = trimStr(tsIn);
        if (txId.empty() || txIds_.contains(txId)) { err = txId.empty() ? "Empty Tx ID." : "Duplicate Tx ID."; return false; }
        if (!accounts_.contains(fId) || !accounts_.contains(tId)) { err = "Unknown account."; return false; }
        if (fId == tId) { err = "Self-transfer rejected."; return false; }
        if (amt <= 0.0 || std::isnan(amt) || std::isinf(amt)) { err = "Amount must be > 0."; return false; }
        long long ep = 0; if (!parseTimestamp(ts, ep, err)) return false;
        Transaction tx{txId, fId, tId, amt, ts, ep, false, ""};
        bool chrono = transactions_.empty() || ep >= transactions_.back().epochSec;
        txIds_.put(txId, true); transactions_.pushBack(tx);
        if (Account* s = accounts_.get(fId)) s->balance = fsMax(0.0, s->balance - amt);
        if (Account* r = accounts_.get(tId)) r->balance += amt;
        if (chrono) { int u = graph_.ensureNode(fId), v = graph_.ensureNode(tId); graph_.addEdge(transactions_.back()); processSlidingWindows(transactions_.back()); detectCyclesFromEdge(u, v, ts); detectLinkedGroups(); recomputeRiskScores(); }
        else reanalyzeAll(false);
        return true;
    }
    void reanalyzeAll(bool resetAlerts) {
        graph_.clear(); patterns_.clear(); linkedGroups_.clear(); seenPatterns_.clear(); nextPatternSeq_ = 1;
        if (resetAlerts) { alertQueue_.clear(); reviewedAlerts_.clear(); undoStack_.clear(); seenAlerts_.clear(); nextAlertSeq_ = 1; }
        DynArray<std::string> ids = accounts_.keys();
        for (int i = 0; i < ids.size(); ++i) if (Account* a = accounts_.get(ids[i])) { a->resetRiskSignals(); graph_.ensureNode(a->id); }
        if (!transactions_.empty()) {
            MaxHeap<Transaction, TxTimeLess>::heapSortAscending(transactions_);
            for (int i = 0; i < transactions_.size(); ++i) {
                transactions_[i].isCycleEdge = false; transactions_[i].flagSummary.clear();
                int u = graph_.ensureNode(transactions_[i].fromId), v = graph_.ensureNode(transactions_[i].toId);
                graph_.addEdge(transactions_[i]); processSlidingWindows(transactions_[i]); detectCyclesFromEdge(u, v, transactions_[i].timestampStr);
            }
        }
        detectLinkedGroups(); recomputeRiskScores();
    }
    const Alert* peekNextAlert() const { return alertQueue_.front(); }
    bool reviewNextAlert(const std::string& dec, const std::string& note, std::string& err) {
        Alert cur; if (!alertQueue_.dequeue(cur)) { err = "No pending alerts."; return false; }
        if (dec != "CONFIRMED_FRAUD" && dec != "DISMISSED" && dec != "ESCALATED") { alertQueue_.pushFront(cur); err = "Invalid decision."; return false; }
        Account* a = accounts_.get(cur.accountId); undoStack_.push(UndoAction{cur, a ? a->isFrozen : false, dec});
        cur.status = dec; cur.investigatorNote = sanitizeCsv(note); if (dec == "CONFIRMED_FRAUD" && a) a->isFrozen = true;
        reviewedAlerts_.pushBack(cur); return true;
    }
    bool undoLastReview(std::string& rid, std::string& err) {
        UndoAction u; if (!undoStack_.pop(u)) { err = "Undo stack empty."; return false; }
        for (int i = reviewedAlerts_.size() - 1; i >= 0; --i) if (reviewedAlerts_[i].alertId == u.previousAlert.alertId) { reviewedAlerts_.removeAt(i); break; }
        if (Account* a = accounts_.get(u.previousAlert.accountId)) a->isFrozen = u.previousAccountFrozen;
        Alert rest = u.previousAlert; rest.status = "PENDING"; alertQueue_.pushFront(rest); rid = rest.alertId; return true;
    }
    DynArray<Account> getRankedAccounts(bool suspOnly = false) const {
        DynArray<Account> all = accounts_.values(), out; out.reserve(all.size());
        for (int i = 0; i < all.size(); ++i) if (!suspOnly || all[i].riskScore > 0) out.pushBack(all[i]);
        MaxHeap<Account, AccountRiskLess>::heapSortDescending(out); return out;
    }
    DynArray<Transaction> getTransactions() const { return transactions_; }
    const TransactionGraph& graph() const { return graph_; }
    DynArray<DetectedPattern> getPatterns() const { return patterns_; }
    DynArray<LinkedGroup> getLinkedGroups() const { return linkedGroups_; }
    DynArray<Alert> getPendingAlerts() const { return alertQueue_.toArray(); }
    DynArray<Alert> getReviewedAlerts() const { return reviewedAlerts_; }
    int accountCount() const { return accounts_.size(); }
    int transactionCount() const { return transactions_.size(); }
    int pendingAlertCount() const { return alertQueue_.size(); }
    int undoCount() const { return undoStack_.size(); }
    int highRiskCount() const { DynArray<Account> a = accounts_.values(); int c = 0; for (int i = 0; i < a.size(); ++i) if (a[i].riskLevel == "HIGH") ++c; return c; }
    int suspiciousAccountCount() const { DynArray<Account> a = accounts_.values(); int c = 0; for (int i = 0; i < a.size(); ++i) if (a[i].riskScore > 0) ++c; return c; }
    void clearAllData() { accounts_.clear(); txIds_.clear(); transactions_.clear(); graph_.clear(); patterns_.clear(); linkedGroups_.clear(); seenAlerts_.clear(); seenPatterns_.clear(); alertQueue_.clear(); reviewedAlerts_.clear(); undoStack_.clear(); nextAlertSeq_ = nextPatternSeq_ = 1; }
    bool loadAccountsFromFile(const std::string& path, int& loaded, int& skipped, std::string& err) {
        loaded = skipped = 0; std::ifstream fin(path); if (!fin.is_open()) { err = "Cannot open: " + path; return false; }
        for (std::string line; std::getline(fin, line);) {
            line = trimStr(line); if (line.empty() || line[0] == '#') continue;
            DynArray<std::string> c = splitCsvLine(line); if (c.size() < 6) { ++skipped; continue; }
            if (toLowerStr(c[0]) == "id" || toLowerStr(c[0]) == "account_id") continue;
            Account a; a.id = c[0]; a.name = c[1]; a.phone = c[2]; a.address = c[3]; a.deviceId = c[4];
            try { a.balance = std::stod(c[5]); } catch (...) { ++skipped; continue; }
            if (c.size() >= 7) { std::string f = toLowerStr(c[6]); a.isFrozen = (f == "1" || f == "true" || f == "frozen"); }
            if (a.id.empty() || a.name.empty() || a.balance < 0.0 || accounts_.contains(a.id)) { ++skipped; continue; }
            accounts_.put(a.id, a); graph_.ensureNode(a.id); ++loaded;
        }
        reanalyzeAll(false); return true;
    }
    bool loadTransactionsFromFile(const std::string& path, int& loaded, int& skipped, DynArray<std::string>& errs, std::string& fatal) {
        loaded = skipped = 0; std::ifstream fin(path); if (!fin.is_open()) { fatal = "Cannot open: " + path; return false; }
        int ln = 0;
        for (std::string line; std::getline(fin, line);) {
            ++ln; line = trimStr(line); if (line.empty() || line[0] == '#') continue;
            DynArray<std::string> c = splitCsvLine(line); if (c.size() < 5) { ++skipped; errs.pushBack("Line " + std::to_string(ln)); continue; }
            if (toLowerStr(c[0]) == "tx_id" || toLowerStr(c[0]) == "txid") continue;
            double amt = 0.0; try { amt = std::stod(c[3]); } catch (...) { ++skipped; continue; }
            long long ep = 0; std::string tsErr;
            if (c[0].empty() || txIds_.contains(c[0]) || !accounts_.contains(c[1]) || !accounts_.contains(c[2]) || c[1] == c[2] || amt <= 0.0 || !parseTimestamp(c[4], ep, tsErr)) { ++skipped; errs.pushBack("Line " + std::to_string(ln)); continue; }
            txIds_.put(c[0], true); transactions_.pushBack(Transaction{c[0], c[1], c[2], amt, c[4], ep, false, ""}); ++loaded;
        }
        reanalyzeAll(false); return true;
    }
    bool saveAccountsToFile(const std::string& path) const {
        std::ofstream f(path); if (!f.is_open()) return false; f << "# account_id,name,phone,address,device_id,balance,is_frozen\n";
        DynArray<Account> l = getRankedAccounts(false);
        for (int i = 0; i < l.size(); ++i) f << l[i].id << "," << sanitizeCsv(l[i].name) << "," << sanitizeCsv(l[i].phone) << "," << sanitizeCsv(l[i].address) << "," << sanitizeCsv(l[i].deviceId) << "," << std::fixed << std::setprecision(2) << l[i].balance << "," << (l[i].isFrozen ? "1" : "0") << "\n";
        return true;
    }
    bool saveTransactionsToFile(const std::string& path) const {
        std::ofstream f(path); if (!f.is_open()) return false; f << "# tx_id,from_id,to_id,amount,timestamp\n";
        for (int i = 0; i < transactions_.size(); ++i) f << transactions_[i].txId << "," << transactions_[i].fromId << "," << transactions_[i].toId << "," << std::fixed << std::setprecision(2) << transactions_[i].amount << "," << transactions_[i].timestampStr << "\n";
        return true;
    }
    bool saveAlertsToFile(const std::string& path) const {
        std::ofstream f(path); if (!f.is_open()) return false; f << "# alert_id,account_id,pattern_type,severity,timestamp,status,details,note\n";
        auto wr = [&](const DynArray<Alert>& arr) { for (int i = 0; i < arr.size(); ++i) f << arr[i].alertId << "," << arr[i].accountId << "," << sanitizeCsv(arr[i].patternType) << "," << arr[i].severity << "," << arr[i].timestampStr << "," << arr[i].status << "," << sanitizeCsv(arr[i].details) << "," << sanitizeCsv(arr[i].investigatorNote) << "\n"; };
        wr(alertQueue_.toArray()); wr(reviewedAlerts_); return true;
    }
    bool loadAlertsFromFile(const std::string& path, int& loaded) {
        loaded = 0; std::ifstream fin(path); if (!fin.is_open()) return false;
        alertQueue_.clear(); reviewedAlerts_.clear(); seenAlerts_.clear(); int maxN = 0;
        for (std::string line; std::getline(fin, line);) {
            line = trimStr(line); if (line.empty() || line[0] == '#') continue;
            DynArray<std::string> c = splitCsvLine(line); if (c.size() < 7 || toLowerStr(c[0]) == "alert_id") continue;
            Alert a{c[0], c[1], c[2], c[3], c[6], c[4], c[5], c.size() >= 8 ? c[7] : ""};
            seenAlerts_.put(a.accountId + "|" + a.patternType, true);
            if (a.status == "PENDING") alertQueue_.enqueue(a); else reviewedAlerts_.pushBack(a);
            if (a.alertId.size() > 4 && a.alertId.substr(0, 4) == "ALT-") { try { maxN = fsMax(maxN, std::stoi(a.alertId.substr(4))); } catch (...) {} }
            ++loaded;
        }
        nextAlertSeq_ = fsMax(nextAlertSeq_, maxN + 1); return true;
    }
    bool exportTextReport(const std::string& path) const {
        std::ofstream f(path); if (!f.is_open()) return false;
        f << "=== FRAUDSHIELD RISK AUDIT REPORT ===\nAccounts: " << accountCount() << " | Suspicious: " << suspiciousAccountCount() << " | High-Risk: " << highRiskCount() << " | Tx: " << transactionCount() << " | Pending: " << pendingAlertCount() << "\n\n-- RISK RANKING --\n";
        DynArray<Account> rk = getRankedAccounts(false);
        for (int i = 0; i < rk.size(); ++i) f << "#" << (i + 1) << " " << rk[i].id << " (" << rk[i].name << ") " << rk[i].riskScore << "/100 [" << rk[i].riskLevel << "]" << (rk[i].isFrozen ? " [FROZEN]" : "") << "\n";
        f << "\n-- DETECTED PATTERNS --\n";
        for (int i = 0; i < patterns_.size(); ++i) f << "[" << patterns_[i].patternId << "] " << patterns_[i].type << " (+" << patterns_[i].points << ") | " << patterns_[i].description << "\n";
        f << "\n-- LINKED GROUPS --\n";
        for (int i = 0; i < linkedGroups_.size(); ++i) { f << "Group #" << linkedGroups_[i].groupId << (linkedGroups_[i].isRisky ? " [RISKY] " : " [WATCH] "); for (int j = 0; j < linkedGroups_[i].accountIds.size(); ++j) f << (j ? ", " : "") << linkedGroups_[i].accountIds[j]; f << "\n"; }
        return true;
    }
    void generateRealisticDemoDataset() {
        clearAllData();
        // 14 accounts / 22 transactions: small enough for a clean graph, rich enough to show every pattern and every risk tier.
        struct Seed { const char *id, *nm, *ph, *ad, *dv; double bal; } s[] = {
            {"ACC-1001","Ayesha Siddiqui","0300-4411220","F-10 Islamabad","DEV-881A",480000},{"ACC-1002","Bilal Ahmed","0321-7788991","G-9/4 Islamabad","DEV-992B",315000},
            {"ACC-1003","Zainab Tariq","0300-4411220","Bahria Ph4 Rwp","DEV-304C",620000},{"ACC-1004","Usman Raza","0300-4411220","F-10 Islamabad","DEV-881A",190000},
            {"ACC-1005","Hamza Malik","0345-6120987","DHA Ph2 Isl","DEV-881A",275000},{"ACC-1006","Sanaullah Khan","0312-9098765","Sat Town Rwp","DEV-512D",890000},
            {"ACC-1007","Mahnoor Fatima","0301-1122334","Blue Area Isl","DEV-617E",540000},{"ACC-1008","Daniyal Qureshi","0312-9098765","Gulberg Lhr","DEV-720F",410000},
            {"ACC-1009","Hira Naveed","0303-3344556","Model Town Lhr","DEV-815G",230000},{"ACC-1010","Kamran Javed","0304-4455667","Clifton Khi","DEV-901H",360000},
            {"ACC-1011","Raza Merchant Hub","0309-9900112","Saddar Comm","DEV-506N",950000},{"ACC-1012","Shell Holding Co","0311-1212121","Ind Zone I-9","DEV-506N",1250000},
            {"ACC-1013","Imran Sheikh","0310-1313131","Johar Town Lhr","DEV-718Q",205000},{"ACC-1014","Sadia Butt","0313-1414141","E-11/2 Isl","DEV-819R",330000}
        };
        for (int i = 0; i < 14; ++i) { Account a; a.id = s[i].id; a.name = s[i].nm; a.phone = s[i].ph; a.address = s[i].ad; a.deviceId = s[i].dv; a.balance = s[i].bal; accounts_.put(a.id, a); graph_.ensureNode(a.id); }
        auto ptx = [&](const std::string& id, const std::string& fr, const std::string& to, double amt, const std::string& ts) { long long ep = 0; std::string e; if (parseTimestamp(ts, ep, e)) { txIds_.put(id, true); transactions_.pushBack(Transaction{id, fr, to, amt, ts, ep, false, ""}); } };
        // Clean everyday traffic (stays at score 0)
        ptx("TX-1001","ACC-1013","ACC-1014",6500,"2026-11-10 09:40:00");
        // Circular loop + pass-through (HIGH ring)
        ptx("TX-2001","ACC-1001","ACC-1002",85000,"2026-11-10 11:15:00"); ptx("TX-2002","ACC-1002","ACC-1003",84000,"2026-11-10 11:28:00"); ptx("TX-2003","ACC-1003","ACC-1001",83000,"2026-11-10 11:42:00");
        ptx("TX-2004","ACC-1001","ACC-1004",80000,"2026-11-10 11:50:00");
        // Structuring just under the reporting limit, via a shell company
        ptx("TX-3001","ACC-1004","ACC-1012",94000,"2026-11-10 12:00:00"); ptx("TX-3002","ACC-1004","ACC-1011",97500,"2026-11-10 14:15:00"); ptx("TX-3003","ACC-1004","ACC-1012",98500,"2026-11-10 16:40:00");
        // Rapid pass-through chain: shell -> mule -> cash-out
        ptx("TX-4001","ACC-1012","ACC-1005",96000,"2026-11-10 17:05:00"); ptx("TX-4002","ACC-1005","ACC-1010",91000,"2026-11-10 17:20:00");
        // The shell company itself keeps splitting just-under-limit payouts (structuring)
        ptx("TX-4003","ACC-1012","ACC-1010",93000,"2026-11-10 17:35:00"); ptx("TX-4004","ACC-1012","ACC-1009",97000,"2026-11-10 18:40:00");
        // Fan-out: one sender pays 5 different accounts within an hour; Fan-in: 5 senders pay one hub within an hour
        const char* fo[5] = {"ACC-1007","ACC-1008","ACC-1009","ACC-1010","ACC-1005"};
        const char* fi[5] = {"ACC-1007","ACC-1008","ACC-1009","ACC-1010","ACC-1014"};
        for (int i = 0; i < 5; ++i) {
            std::ostringstream t1, t2; t1 << "2026-11-10 17:" << std::setw(2) << std::setfill('0') << (i * 6 + 22) << ":00"; ptx("TX-500" + std::to_string(i + 1), "ACC-1006", fo[i], 15000 + i * 500, t1.str());
            t2 << "2026-11-10 18:" << std::setw(2) << std::setfill('0') << (i * 5 + 5) << ":00"; ptx("TX-600" + std::to_string(i + 1), fi[i], "ACC-1011", 18000 + i * 400, t2.str());
        }
        reanalyzeAll(true);
    }
    static DynArray<TestResult> runAllUnitTests() {
        DynArray<TestResult> res; auto add = [&](const std::string& n, bool ok, const std::string& m) { res.pushBack(TestResult{n, ok, m}); };
        { DynArray<int> a; for (int i = 0; i < 50; ++i) a.pushBack(i * 2); a.removeAt(0); add("DynArray (Resize & Remove)", a.size() == 49 && a[0] == 2 && a.back() == 98, "50 inserts + removeAt"); }
        { HashTable<std::string, int> ht(7); for (int i = 0; i < 40; ++i) ht.put("K" + std::to_string(i), i); ht.put("K5", 999); add("HashTable (Rehash & Delete)", ht.size() == 40 && *ht.get("K5") == 999 && ht.remove("K10") && !ht.contains("K10"), "40 keys + rehash + O(1)"); }
        { Deque<int> dq; dq.pushBack(10); dq.pushBack(20); dq.pushFront(5); bool ok = *dq.front() == 5 && *dq.back() == 20; dq.popFront(); dq.popBack(); add("Deque (Both Ends)", ok && *dq.front() == 10 && dq.size() == 1, "O(1) front/back ops"); }
        { DynArray<int> v; v.pushBack(15); v.pushBack(90); v.pushBack(40); v.pushBack(5); struct C { bool operator()(int a, int b) const { return a < b; } }; MaxHeap<int, C>::heapSortDescending(v); add("MaxHeap & HeapSort", v[0] == 90 && v[1] == 40 && v[2] == 15 && v[3] == 5, "Descending O(n log n)"); }
        { Queue<std::string> q; q.enqueue("A1"); q.enqueue("A2"); std::string f; bool ok = q.dequeue(f) && f == "A1"; q.pushFront("A1"); Stack<int> st; st.push(1); st.push(2); int t = 0; add("Queue (FIFO) & Stack (LIFO)", ok && *q.front() == "A1" && st.pop(t) && t == 2, "Queue FIFO + Stack LIFO"); }
        { FraudEngine e; std::string err; Account a1; a1.id = "A1"; a1.name = "U1"; a1.balance = 50000; Account a2 = a1; a2.id = "A2"; e.addAccount(a1, err); e.addAccount(a2, err);
          bool ok = !e.addTransaction("T1","A1","X",100,"2026-11-10 10:00:00",err) && !e.addTransaction("T2","A1","A1",100,"2026-11-10 10:00:00",err) && !e.addTransaction("T3","A1","A2",-5,"2026-11-10 10:00:00",err) && !e.addTransaction("T4","A1","A2",100,"2026-02-30 10:00:00",err) && e.addTransaction("T5","A1","A2",500,"2026-11-10 10:00:00",err) && !e.addTransaction("T5","A1","A2",500,"2026-11-10 10:05:00",err);
          add("Input Validation & Edge Cases", ok, "Rejected unknown, self, <=0, bad date, dup ID"); }
        { FraudEngine e; e.generateRealisticDemoDataset(); const Account *a1 = e.findAccount("ACC-1001"), *a4 = e.findAccount("ACC-1004"), *a6 = e.findAccount("ACC-1006"), *a15 = e.findAccount("ACC-1011"), *a5 = e.findAccount("ACC-1005");
          int pre = e.pendingAlertCount(); std::string err, rid, fid = e.peekNextAlert() ? e.peekNextAlert()->alertId : "";
          bool ok = a1 && a1->hasCircular && a1->hasLinkedGroup && a4 && a4->hasStructuring && a6 && a6->hasFanOut && a15 && a15->hasFanIn && a5 && a5->hasRapidPassThrough && e.reviewNextAlert("CONFIRMED_FRAUD", "ok", err) && e.undoLastReview(rid, err) && rid == fid && e.pendingAlertCount() == pre;
          add("End-to-End Pipeline & Undo", ok, "All 6 patterns + FIFO Queue + LIFO Undo"); }
        { FraudEngine e; e.generateRealisticDemoDataset(); const Account *r7 = e.findAccount("ACC-1007"), *r16 = e.findAccount("ACC-1012"), *r17 = e.findAccount("ACC-1013"); const int p = e.config().pointsReceiver;
          add("Receiver Scoring", p > 0 && r7 && r7->hasSuspiciousReceipt && r7->riskScore >= p && r16 && r16->hasSuspiciousReceipt && r17 && !r17->hasSuspiciousReceipt && r17->riskScore == 0, "Fan-out/structuring/pass-through receivers scored; clean = 0"); }
        { FraudEngine c; std::string err; Account c1; c1.id = "C1"; c1.name = "Clean1"; c1.balance = 10000; Account c2 = c1; c2.id = "C2"; c.addAccount(c1, err); c.addAccount(c2, err); c.addTransaction("TC1","C1","C2",2500,"2026-11-10 09:00:00",err);
          add("Clean Data (Zero False Positives)", c.suspiciousAccountCount() == 0 && c.pendingAlertCount() == 0, "Normal transfer -> 0 alerts"); }
        return res;
    }
};
} // namespace fs
