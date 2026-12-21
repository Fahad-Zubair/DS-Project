#pragma once
// FraudShield backend: custom containers, transaction graph, fraud analysis, and file persistence.
// Refactored backend using standard-library containers and two manual data structures.
// C++17: custom Stack and MaxHeap; standard containers for all other storage.
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <deque>
#include <exception>
#include <queue>
#include <stack>
#include <unordered_map>
#include <vector>
#include <cstdint>
#include <fstream>
#include <functional>
#include <unordered_set>
#include <utility>
#include <iomanip>
#include <sstream>
#include <string>

using namespace std;
namespace fs {
    inline string trimStr(const string& s) {
        size_t a = 0, b = s.size();
        while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
        while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
        return s.substr(a, b - a);
    }
    inline string toLowerStr(string s) {
        for (size_t i = 0; i < s.size(); ++i) if (s[i] >= 'A' && s[i] <= 'Z') s[i] = static_cast<char>(s[i] - 'A' + 'a');
        return s;
    }
    inline string sanitizeCsv(const string& s) {
        string o;
        o.reserve(s.size());
        for (char c : s) o += (c == ',' ? ';' : (c == '\r' || c == '\n') ? ' ' : c);
        return trimStr(o);
    }
    inline string formatMoney(double amount) {
        ostringstream oss;
        oss << fixed << setprecision(0) << amount;
        string raw = oss.str(), pfx, grp;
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
    // Standard-library containers handle ordinary storage and lookup.
    // Only Stack and MaxHeap below are implemented manually.
    inline vector<string> splitCsvLine(const string& line) {
        vector<string> parts;
        string current;
        stringstream input(line);
        bool foundField = false;
        for (string field; getline(input, field, ',');) { parts.push_back(trimStr(field)); foundField = true; }
        if (!foundField || (!line.empty() && line.back() == ',')) parts.emplace_back();
        return parts;
    }

    // -----------------------------------------------------------------------------
    // Domain models and fraud configuration
    // -----------------------------------------------------------------------------
    struct FraudConfig {
        double reportingLimit = 100000.0, structuringMinPct = 90.0, structuringMaxPct = 99.0, rapidPassMinAmount = 50000.0, rapidPassRatioPct = 85.0;
        int structuringMinCount = 3, structuringWindowHours = 24, fanOutThreshold = 5, fanInThreshold = 5, fanWindowMinutes = 60, rapidPassWindowMinutes = 60;
        int pointsCircular = 15, pointsFan = 25, pointsStructuring = 40, pointsLinkedGroup = 15, pointsRapidPass = 15, highRiskThreshold = 70, mediumRiskThreshold = 40, pointsReceiver = 10;
    }
    ;
    struct WindowTx {
        string txId, counterpartyId;
        double amount = 0.0;
        long long epochSec = 0;
    }
    ;
    struct Account {
        string id, name, phone, address, deviceId;
        double balance = 0.0;
        bool isFrozen = false;
        bool hasCircular = false, hasFanOut = false, hasFanIn = false, hasStructuring = false, hasLinkedGroup = false, hasRapidPassThrough = false, hasSuspiciousReceipt = false;
        int riskScore = 0, linkedGroupId = -1;
        string riskLevel = "LOW";
        deque<WindowTx> outWindow1h, inWindow1h, structWindow24h;
        void resetRiskSignals() {
            hasCircular = hasFanOut = hasFanIn = hasStructuring = hasLinkedGroup = hasRapidPassThrough = hasSuspiciousReceipt = false;
            riskScore = 0;
            linkedGroupId = -1;
            riskLevel = "LOW";
            outWindow1h.clear();
            inWindow1h.clear();
            structWindow24h.clear();
        }
    }
    ;
    struct AccountRiskLess {
        bool operator()(const Account& a, const Account& b) const {
            return a.riskScore != b.riskScore ? a.riskScore < b.riskScore : a.id > b.id;
        }
    }
    ;
    struct Transaction {
        string txId, fromId, toId;
        double amount = 0.0;
        string timestampStr;
        long long epochSec = 0;
        bool isCycleEdge = false;
        string flagSummary;
    }
    ;
    struct TxTimeLess {
        bool operator()(const Transaction& a, const Transaction& b) const {
            return a.epochSec != b.epochSec ? a.epochSec < b.epochSec : a.txId < b.txId;
        }
    }
    ;
    struct GraphEdge {
        string txId;
        int fromIdx = -1, toIdx = -1;
        string fromId, toId;
        double amount = 0.0;
        bool isCycleEdge = false;
    }
    ;
    // Typed adapters expose pointers and snapshots while storage remains in STL maps.
    // unordered_map lookup/insertion is average O(1); collecting keys/values is O(n).
    inline int* mapFind(unordered_map<string, int>& values, const string& key) {
        auto it = values.find(key); return it == values.end() ? nullptr : &it->second;
    }
    inline const int* mapFind(const unordered_map<string, int>& values, const string& key) {
        auto it = values.find(key); return it == values.end() ? nullptr : &it->second;
    }
    inline Account* mapFind(unordered_map<string, Account>& values, const string& key) {
        auto it = values.find(key); return it == values.end() ? nullptr : &it->second;
    }
    inline const Account* mapFind(const unordered_map<string, Account>& values, const string& key) {
        auto it = values.find(key); return it == values.end() ? nullptr : &it->second;
    }
    inline vector<int>* mapFind(unordered_map<string, vector<int>>& values, const string& key) {
        auto it = values.find(key); return it == values.end() ? nullptr : &it->second;
    }
    inline vector<string> mapKeys(const unordered_map<string, bool>& values) {
        vector<string> result; result.reserve(values.size());
        for (const auto& item : values) result.push_back(item.first);
        return result;
    }
    inline vector<string> mapKeys(const unordered_map<string, Account>& values) {
        vector<string> result; result.reserve(values.size());
        for (const auto& item : values) result.push_back(item.first);
        return result;
    }
    inline vector<string> mapKeys(const unordered_map<string, int>& values) {
        vector<string> result; result.reserve(values.size());
        for (const auto& item : values) result.push_back(item.first);
        return result;
    }
    inline vector<Account> mapValues(const unordered_map<string, Account>& values) {
        vector<Account> result; result.reserve(values.size());
        for (const auto& item : values) result.push_back(item.second);
        return result;
    }
    inline vector<vector<int>> mapValues(const unordered_map<string, vector<int>>& values) {
        vector<vector<int>> result; result.reserve(values.size());
        for (const auto& item : values) result.push_back(item.second);
        return result;
    }
    // 7. TransactionGraph - Weighted Directed Adjacency List (O(1) addEdge)
    // Directed graph: adjacency-list edge insertion is O(1) amortized; DFS cycle checks are O(V + E).
    class TransactionGraph {
        unordered_map<string, int> idToIdx_;
        vector<string> idxToId_;
        vector<vector<GraphEdge>> adjOut_;
        int edgeCount_ = 0;
        public:
        int ensureNode(const string& id) {
            if (int* ex = mapFind(idToIdx_, id)) return *ex;
            int idx = static_cast<int>(idxToId_.size());
            idToIdx_.insert_or_assign(id, idx);
            idxToId_.push_back(id);
            adjOut_.push_back(vector<GraphEdge>());
            return idx;
        }
        int getNodeIndex(const string& id) const {
            const int* p = mapFind(idToIdx_, id);
            return p ? *p : -1;
        }
        string getNodeId(int i) const {
            return (i >= 0 && static_cast<size_t>(i) < idxToId_.size()) ? idxToId_[static_cast<size_t>(i)] : "";
        }
        bool addEdge(const Transaction& tx) {
            int u = getNodeIndex(tx.fromId), v = getNodeIndex(tx.toId);
            if (u < 0 || v < 0) return false;
            adjOut_[u].push_back(GraphEdge{tx.txId, u, v, tx.fromId, tx.toId, tx.amount, tx.isCycleEdge});
            ++edgeCount_;
            return true;
        }
        // Edge marking scans the adjacency lists: O(E) for the current graph representation.
        void markEdgeAsCycle(const string& txId) {
            for (int u = 0; u < adjOut_.size(); ++u) for (int j = 0; j < adjOut_[u].size(); ++j) if (adjOut_[u][j].txId == txId) adjOut_[u][j].isCycleEdge = true;
        }
        const vector<GraphEdge>& outEdges(int u) const {
            return adjOut_[u];
        }
        int vertexCount() const {
            return static_cast<int>(idxToId_.size());
        }
        void clear() {
            idToIdx_.clear();
            idxToId_.clear();
            adjOut_.clear();
            edgeCount_ = 0;
        }
        vector<GraphEdge> allEdges() const {
            vector<GraphEdge> o;
            o.reserve(edgeCount_);
            for (int u = 0; u < adjOut_.size(); ++u) for (int j = 0; j < adjOut_[u].size(); ++j) o.push_back(adjOut_[u][j]);
            return o;
        }
    }
    ;
    struct DetectedPattern {
        string patternId, type, primaryAccountId, description;
        vector<string> involvedAccounts;
        string timestampStr;
        int points = 0;
    }
    ;
    struct LinkedGroup {
        int groupId = 0;
        vector<string> accountIds, sharedAttributes;
        bool isRisky = false;
    }
    ;
    struct Alert {
        string alertId, accountId, patternType, severity, details, timestampStr, status = "PENDING", investigatorNote;
    }
    ;
    struct UndoAction {
        Alert previousAlert;
        bool previousAccountFrozen = false;
        string actionTaken;
    }
    ;
    struct TestResult {
        string name;
        bool passed = false;
        string message;
    }
    ;
    // Custom LIFO history stack. Push/pop are O(1) amortized; growth copies O(n) items.
    class Stack {
        UndoAction* items_ = nullptr;
        size_t size_ = 0;
        size_t capacity_ = 0;
        void grow() {
            size_t nextCapacity = capacity_ == 0 ? 8 : capacity_ * 2;
            UndoAction* next = new UndoAction[nextCapacity];
            for (size_t i = 0; i < size_; ++i) next[i] = items_[i];
            delete[] items_; items_ = next; capacity_ = nextCapacity;
        }
    public:
        Stack() = default;
        Stack(const Stack&) = delete;
        Stack& operator=(const Stack&) = delete;
        ~Stack() { delete[] items_; }
        void push(const UndoAction& item) { if (size_ == capacity_) grow(); items_[size_++] = item; }
        bool pop(UndoAction& item) { if (size_ == 0) return false; item = items_[--size_]; return true; }
        void clear() { size_ = 0; }
        size_t size() const { return size_; }
    };

    // Custom max-heap for account ranking. Insert/extract are O(log n); storage is O(n).
    // Raw array storage keeps this structure independent of STL containers and algorithms.
    class MaxHeap {
        Account* items_ = nullptr;
        size_t size_ = 0;
        size_t capacity_ = 0;
        static bool higherPriority(const Account& left, const Account& right) {
            return AccountRiskLess{}(right, left);
        }
        void grow() {
            size_t nextCapacity = capacity_ == 0 ? 8 : capacity_ * 2;
            Account* next = new Account[nextCapacity];
            for (size_t i = 0; i < size_; ++i) next[i] = items_[i];
            delete[] items_; items_ = next; capacity_ = nextCapacity;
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
        void insert(const Account& account) {
            if (size_ == capacity_) grow();
            size_t index = size_++;
            items_[index] = account;
            while (index > 0) {
                size_t parent = (index - 1) / 2;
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
    inline bool popOldestAlert(deque<Alert>& alerts, Alert& result) {
        if (alerts.empty()) return false;
        result = alerts.front(); alerts.pop_front(); return true;
    }
    inline bool popOldestString(deque<string>& values, string& result) {
        if (values.empty()) return false;
        result = values.front(); values.pop_front(); return true;
    }
    inline bool parseTimestamp(const string& str, long long& outEpoch, string& outErr) {
        string s = trimStr(str);
        if (s.size() != 19 || s[4] != '-' || s[7] != '-' || (s[10] != ' ' && s[10] != 'T') || s[13] != ':' || s[16] != ':') {
            outErr = "Must be YYYY-MM-DD HH:MM:SS";
            return false;
        }
        auto pd = [&](int pos, int len, int& v) {
            v = 0;
            for (int i = 0; i < len; ++i) {
                char c = s[static_cast<size_t>(pos + i)];
                if (c < '0' || c > '9') return false;
                v = v * 10 + (c - '0');
            }
            return true;
        }
        ;
        int Y, M, D, h, m, sec;
        if (!pd(0,4,Y) || !pd(5,2,M) || !pd(8,2,D) || !pd(11,2,h) || !pd(14,2,m) || !pd(17,2,sec)) {
            outErr = "Non-numeric date";
            return false;
        }
        if (Y < 1970 || Y > 2100 || M < 1 || M > 12 || D < 1 || D > 31 || h > 23 || m > 59 || sec > 59) {
            outErr = "Date/time out of range";
            return false;
        }
        int md[] = {
            31, 28 + ((Y % 4 == 0 && Y % 100 != 0) || Y % 400 == 0), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
        }
        ;
        if (D > md[M - 1]) {
            outErr = "Invalid day for month";
            return false;
        }
        int y = Y - (M <= 2 ? 1 : 0), era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
        int doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        outEpoch = (static_cast<long long>(era) * 146097LL + doe - 719468LL) * 86400LL + h * 3600LL + m * 60LL + sec;
        return true;
    }
    // Core 5-Stage Fraud Detection Engine
    // Coordinates validation, fraud detection, risk scoring, alerts, and persistence.
    class FraudEngine {
        FraudConfig config_;
        unordered_map<string, Account> accounts_;
        unordered_map<string, bool> txIds_, seenAlerts_, seenPatterns_;
        vector<Transaction> transactions_;
        TransactionGraph graph_;
        vector<DetectedPattern> patterns_;
        vector<LinkedGroup> linkedGroups_;
        deque<Alert> alertQueue_;
        vector<Alert> reviewedAlerts_;
        Stack undoStack_;
        int nextAlertSeq_ = 1, nextPatternSeq_ = 1;
        string configPath_ = "fraudshield_config.txt";
        void addFlag(Transaction& tx, const string& f) {
            if (tx.flagSummary.find(f) == string::npos) {
                if (!tx.flagSummary.empty()) tx.flagSummary += "; ";
                tx.flagSummary += f;
            }
        }
        void addPatternAndAlert(const string& pKey, const string& type, const string& accId, const string& desc, const vector<string>& inv, const string& ts, int pts) {
            if (seenPatterns_.find(pKey) != seenPatterns_.end()) return;
            seenPatterns_.insert_or_assign(pKey, true);
            patterns_.push_back(DetectedPattern{"PAT-" + to_string(nextPatternSeq_++), type, accId, desc, inv, ts, pts});
            if (seenAlerts_.find(accId + "|" + type) == seenAlerts_.end()) {
                seenAlerts_.insert_or_assign(accId + "|" + type, true);
                alertQueue_.push_back(Alert{"ALT-" + to_string(nextAlertSeq_++), accId, type, pts >= 40 ? "HIGH" : (pts >= 25 ? "MEDIUM" : "LOW"), desc, ts, "PENDING", ""});
            }
        }
        // Check whether the newly added edge closes a path back to its source.
        // Matching edges are marked so the resulting circular pattern can be scored.
        void detectCyclesFromEdge(int startU, int targetV, const string& ts) {
            int n = graph_.vertexCount();
            if (n <= 0 || startU < 0 || targetV < 0 || startU == targetV) return;
            vector<int> vis, par;
            vis.resize(n, 0);
            par.resize(n, -1);
            vector<string> parTx;
            parTx.resize(n, "");
            stack<int> dfs;
            dfs.push(targetV);
            vis[targetV] = 1;
            bool found = false;
            while (!dfs.empty()) {
                int c = dfs.top();
                dfs.pop();
                if (c == startU) {
                    found = true;
                    break;
                }
                const vector<GraphEdge>& es = graph_.outEdges(c);
                for (int i = 0; i < es.size(); ++i) if (!vis[es[i].toIdx]) {
                    vis[es[i].toIdx] = 1;
                    par[es[i].toIdx] = c;
                    parTx[es[i].toIdx] = es[i].txId;
                    dfs.push(es[i].toIdx);
                }
            }
            if (!found) return;
            stack<string> pathSt;
            vector<string> cycNodes, cycTxs;
            const vector<GraphEdge>& ue = graph_.outEdges(startU);
            for (size_t i = ue.size(); i > 0; --i) {
                if (ue[i - 1].toIdx == targetV) {
                    cycTxs.push_back(ue[i - 1].txId);
                    break;
                }
            }
            for (int c = startU; c != -1 && c != targetV; c = par[c]) {
                pathSt.push(graph_.getNodeId(c));
                if (!parTx[c].empty()) cycTxs.push_back(parTx[c]);
            }
            pathSt.push(graph_.getNodeId(targetV));
            pathSt.push(graph_.getNodeId(startU));
            while (!pathSt.empty()) {
                cycNodes.push_back(pathSt.top());
                pathSt.pop();
            }
            int body = static_cast<int>(cycNodes.size()) - 1;
            if (body < 2) return;
            int mp = 0;
            for (int i = 1; i < body; ++i) if (cycNodes[i] < cycNodes[mp]) mp = i;
            string sig = "CYCLE:";
            for (int k = 0; k < body; ++k) sig += (k ? "->" : "") + cycNodes[(mp + k) % body];
            for (int i = 0; i < cycTxs.size(); ++i) {
                graph_.markEdgeAsCycle(cycTxs[i]);
                for (int t = 0; t < transactions_.size(); ++t) if (transactions_[t].txId == cycTxs[i]) {
                    transactions_[t].isCycleEdge = true;
                    addFlag(transactions_[t], "Circular Transfer");
                }
            }
            string pStr;
            for (int i = 0; i < cycNodes.size(); ++i) {
                pStr += (i ? " -> " : "") + cycNodes[i];
                if (Account* a = mapFind(accounts_, cycNodes[i])) a->hasCircular = true;
            }
            addPatternAndAlert(sig, "Circular Transfer", graph_.getNodeId(startU), "Circular loop: " + pStr, cycNodes, ts, config_.pointsCircular);
        }
        // Update time-based transaction windows and evaluate fan, structuring,
        // rapid pass-through, and suspicious-receipt signals for this transaction.
        // Sliding-window scans are O(W) per transaction, where W is the active window size.
        // deque insertion/removal at either end is O(1); distinct-counterparty lookup is average O(1).
        void processSlidingWindows(Transaction& tx) {
            Account* s = mapFind(accounts_, tx.fromId), * r = mapFind(accounts_, tx.toId);
            if (!s || !r) return;
            long long fw = config_.fanWindowMinutes * 60LL, sw = config_.structuringWindowHours * 3600LL, rw = config_.rapidPassWindowMinutes * 60LL;
            auto trimPush = [](deque<WindowTx>& dq, const WindowTx& item, long long win) {
                while (!dq.empty() && (item.epochSec - dq.front().epochSec) > win) dq.pop_front();
                dq.push_back(item);
            }
            ;
            trimPush(s->outWindow1h, WindowTx{tx.txId, tx.toId, tx.amount, tx.epochSec}, fw);
            unordered_map<string, bool> uRec(31);
            vector<WindowTx> ol = vector<WindowTx>(s->outWindow1h.begin(), s->outWindow1h.end());
            for (int i = 0; i < ol.size(); ++i) uRec.insert_or_assign(ol[i].counterpartyId, true);
            if (uRec.size() >= config_.fanOutThreshold) {
                for (int i = 0; i < ol.size(); ++i) if (Account* ra = mapFind(accounts_, ol[i].counterpartyId)) ra->hasSuspiciousReceipt = true;
                s->hasFanOut = true;
                addFlag(tx, "Fan-Out");
                vector<string> inv = mapKeys(uRec);
                inv.push_back(s->id);
                addPatternAndAlert("FANOUT:" + s->id, "Fan-Out", s->id, s->id + " paid " + to_string(uRec.size()) + " accounts in " + to_string(config_.fanWindowMinutes) + "m", inv, tx.timestampStr, config_.pointsFan);
            }
            trimPush(r->inWindow1h, WindowTx{tx.txId, tx.fromId, tx.amount, tx.epochSec}, fw);
            unordered_map<string, bool> uSnd(31);
            vector<WindowTx> il = vector<WindowTx>(r->inWindow1h.begin(), r->inWindow1h.end());
            for (int i = 0; i < il.size(); ++i) uSnd.insert_or_assign(il[i].counterpartyId, true);
            if (uSnd.size() >= config_.fanInThreshold) {
                r->hasFanIn = true;
                addFlag(tx, "Fan-In");
                vector<string> inv = mapKeys(uSnd);
                inv.push_back(r->id);
                addPatternAndAlert("FANIN:" + r->id, "Fan-In", r->id, r->id + " received from " + to_string(uSnd.size()) + " accounts in " + to_string(config_.fanWindowMinutes) + "m", inv, tx.timestampStr, config_.pointsFan);
            }
            trimPush(s->structWindow24h, WindowTx{tx.txId, tx.toId, tx.amount, tx.epochSec}, sw);
            double lo = config_.reportingLimit * (config_.structuringMinPct / 100.0), hi = config_.reportingLimit * (config_.structuringMaxPct / 100.0);
            vector<WindowTx> sl = vector<WindowTx>(s->structWindow24h.begin(), s->structWindow24h.end());
            int nCnt = 0;
            double nSum = 0.0;
            for (int i = 0; i < sl.size(); ++i) if (sl[i].amount >= lo && sl[i].amount <= hi) {
                ++nCnt;
                nSum += sl[i].amount;
            }
            if (nCnt >= config_.structuringMinCount) {
                for (int i = 0; i < sl.size(); ++i) if (sl[i].amount >= lo && sl[i].amount <= hi) if (Account* ra = mapFind(accounts_, sl[i].counterpartyId)) ra->hasSuspiciousReceipt = true;
                s->hasStructuring = true;
                addFlag(tx, "Structuring");
                vector<string> inv;
                inv.push_back(s->id);
                addPatternAndAlert("STRUCT:" + s->id, "Structuring", s->id, s->id + " made " + to_string(nCnt) + " transfers (" + formatMoney(nSum) + ") near " + formatMoney(config_.reportingLimit), inv, tx.timestampStr, config_.pointsStructuring);
            }
            vector<WindowTx> rin = vector<WindowTx>(s->inWindow1h.begin(), s->inWindow1h.end());
            double inTot = 0.0;
            string src;
            for (int i = 0; i < rin.size(); ++i) if (tx.epochSec - rin[i].epochSec >= 0 && tx.epochSec - rin[i].epochSec <= rw) {
                inTot += rin[i].amount;
                if (src.empty()) src = rin[i].counterpartyId;
            }
            if (inTot >= config_.rapidPassMinAmount && tx.amount >= inTot * (config_.rapidPassRatioPct / 100.0)) {
                r->hasSuspiciousReceipt = true;
                s->hasRapidPassThrough = true;
                addFlag(tx, "Rapid Pass-Through");
                vector<string> inv;
                if (!src.empty()) inv.push_back(src);
                inv.push_back(s->id);
                inv.push_back(tx.toId);
                addPatternAndAlert("PASS:" + s->id, "Rapid Pass-Through", s->id, s->id + " received " + formatMoney(inTot) + " and forwarded " + formatMoney(tx.amount) + " to " + tx.toId, inv, tx.timestampStr, config_.pointsRapidPass);
            }
        }
        // Build connected groups: expected O(A + E) with hash indexing; adjacency traversal is O(V + E).
        // Groups are then classified using their size and other detected risk signals.
        void detectLinkedGroups() {
            linkedGroups_.clear();
            vector<string> ids = mapKeys(accounts_);
            int n = static_cast<int>(ids.size());
            if (n == 0) return;
            unordered_map<string, vector<int>> pm(n * 2 + 7), am(n * 2 + 7), dm(n * 2 + 7);
            auto addAt = [](unordered_map<string, vector<int>>& t, const string& v, int idx) {
                string k = toLowerStr(trimStr(v));
                if (k.empty() || k == "-" || k == "n/a") return;
                if (vector<int>* l = mapFind(t, k)) l->push_back(idx);
                else {
                    vector<int> a;
                    a.push_back(idx);
                    t.insert_or_assign(k, a);
                }
            }
            ;
            for (int i = 0; i < n; ++i) if (const Account* a = mapFind(accounts_, ids[i])) {
                addAt(pm, a->phone, i);
                addAt(am, a->address, i);
                addAt(dm, a->deviceId, i);
            }
            vector<vector<int>> adj;
            adj.resize(n);
            auto conn = [&](const unordered_map<string, vector<int>>& tbl) {
                vector<vector<int>> gs = mapValues(tbl);
                for (int g = 0; g < gs.size(); ++g) for (int i = 0; i < gs[g].size(); ++i) for (int j = i + 1; j < gs[g].size(); ++j) {
                    int u = gs[g][i], v = gs[g][j];
                    if (find(adj[u].begin(), adj[u].end(), v) == adj[u].end()) adj[u].push_back(v);
                    if (find(adj[v].begin(), adj[v].end(), u) == adj[v].end()) adj[v].push_back(u);
                }
            }
            ;
            conn(pm);
            conn(am);
            conn(dm);
            vector<int> vis;
            vis.resize(n, 0);
            int gSeq = 1;
            for (int i = 0; i < n; ++i) {
                if (vis[i] || adj[i].empty()) continue;
                LinkedGroup lg;
                lg.groupId = gSeq++;
                stack<int> dfs;
                dfs.push(i);
                vis[i] = 1;
                vector<int> comp;
                while (!dfs.empty()) {
                    int u = dfs.top();
                    dfs.pop();
                    comp.push_back(u);
                    lg.accountIds.push_back(ids[u]);
                    for (int k = 0; k < adj[u].size(); ++k) if (!vis[adj[u][k]]) {
                        vis[adj[u][k]] = 1;
                        dfs.push(adj[u][k]);
                    }
                }
                if (lg.accountIds.size() < 2) continue;
                unordered_map<string, int> pc(13), ac(13), dc(13);
                bool otherSig = false, sDev = false, sPhn = false, dummy = false;
                auto inc = [](unordered_map<string, int>& t, const string& r) {
                    string k = trimStr(r);
                    if (!k.empty() && k != "-") {
                        int* p = mapFind(t, k);
                        t.insert_or_assign(k, p ? *p + 1 : 1);
                    }
                }
                ;
                for (int c = 0; c < comp.size(); ++c) if (const Account* a = mapFind(accounts_, ids[comp[c]])) {
                    if (a->hasCircular || a->hasFanOut || a->hasFanIn || a->hasStructuring || a->hasRapidPassThrough) otherSig = true;
                    inc(pc, a->phone);
                    inc(ac, a->address);
                    inc(dc, a->deviceId);
                }
                auto col = [&](const unordered_map<string, int>& t, const string& px, bool& fl) {
                    vector<string> ks = mapKeys(t);
                    for (int k = 0; k < ks.size(); ++k) if (*mapFind(t, ks[k]) >= 2) {
                        fl = true;
                        lg.sharedAttributes.push_back(px + ks[k]);
                    }
                }
                ;
                col(pc, "Phone: ", sPhn);
                col(ac, "Address: ", dummy);
                col(dc, "Device: ", sDev);
                lg.isRisky = (lg.accountIds.size() >= 3) || sDev || sPhn || otherSig;
                for (int c = 0; c < comp.size(); ++c) if (Account* a = mapFind(accounts_, ids[comp[c]])) {
                    a->linkedGroupId = lg.groupId;
                    if (lg.isRisky) a->hasLinkedGroup = true;
                }
                if (lg.isRisky) {
                    string atS, acS;
                    for (int s = 0; s < lg.sharedAttributes.size(); ++s) atS += (s ? ", " : "") + lg.sharedAttributes[s];
                    for (int a = 0; a < lg.accountIds.size(); ++a) acS += (a ? ", " : "") + lg.accountIds[a];
                    addPatternAndAlert("LINKED:" + to_string(lg.groupId), "Linked Group", lg.accountIds[0], "Group #" + to_string(lg.groupId) + " (" + acS + ") [" + atS + "]", lg.accountIds, transactions_.empty() ? "2026-11-01 00:00:00" : transactions_.back().timestampStr, config_.pointsLinkedGroup);
                }
                linkedGroups_.push_back(lg);
            }
        }
        // Combine the active fraud signals using configured weights and cap the score at 100.
        // Risk recomputation visits each account and its active transaction signals: O(A + T) overall.
        void recomputeRiskScores() {
            vector<string> ids = mapKeys(accounts_);
            for (int i = 0; i < ids.size(); ++i) if (Account* a = mapFind(accounts_, ids[i])) {
                int sc = (a->hasCircular ? config_.pointsCircular : 0) + ((a->hasFanOut || a->hasFanIn) ? config_.pointsFan : 0) + (a->hasStructuring ? config_.pointsStructuring : 0) + (a->hasLinkedGroup ? config_.pointsLinkedGroup : 0) + (a->hasRapidPassThrough ? config_.pointsRapidPass : 0) + (a->hasSuspiciousReceipt ? config_.pointsReceiver : 0);
                a->riskScore = min(100, sc);
                a->riskLevel = a->riskScore > config_.highRiskThreshold ? "HIGH" : (a->riskScore >= config_.mediumRiskThreshold ? "MEDIUM" : "LOW");
            }
        }
        public:
        const FraudConfig& config() const {
            return config_;
        }
        void setConfig(const FraudConfig& c) {
            config_ = c;
            reanalyzeAll(false);
        }
        // Read key=value settings. Invalid individual values are ignored, preserving defaults.
        bool loadConfig(const string& path = "fraudshield_config.txt") {
            configPath_ = path;
            ifstream fin(path);
            if (!fin.is_open()) return false;

            // Build the dispatch table once. Each setting lookup is average O(1).
            const unordered_map<string, function<void(const string&)>> setters = {
                {"reporting_limit", [&](const string& value) { config_.reportingLimit = stod(value); }},
                {"structuring_min_pct", [&](const string& value) { config_.structuringMinPct = stod(value); }},
                {"structuring_max_pct", [&](const string& value) { config_.structuringMaxPct = stod(value); }},
                {"structuring_min_count", [&](const string& value) { config_.structuringMinCount = stoi(value); }},
                {"structuring_window_hours", [&](const string& value) { config_.structuringWindowHours = stoi(value); }},
                {"fan_out_threshold", [&](const string& value) { config_.fanOutThreshold = stoi(value); }},
                {"fan_in_threshold", [&](const string& value) { config_.fanInThreshold = stoi(value); }},
                {"fan_window_minutes", [&](const string& value) { config_.fanWindowMinutes = stoi(value); }},
                {"rapid_passthrough_window_minutes", [&](const string& value) { config_.rapidPassWindowMinutes = stoi(value); }},
                {"rapid_passthrough_min_amount", [&](const string& value) { config_.rapidPassMinAmount = stod(value); }},
                {"rapid_passthrough_ratio_pct", [&](const string& value) { config_.rapidPassRatioPct = stod(value); }},
                {"points_circular", [&](const string& value) { config_.pointsCircular = stoi(value); }},
                {"points_fan", [&](const string& value) { config_.pointsFan = stoi(value); }},
                {"points_structuring", [&](const string& value) { config_.pointsStructuring = stoi(value); }},
                {"points_receiver", [&](const string& value) { config_.pointsReceiver = stoi(value); }},
                {"points_linked_group", [&](const string& value) { config_.pointsLinkedGroup = stoi(value); }},
                {"points_rapid_passthrough", [&](const string& value) { config_.pointsRapidPass = stoi(value); }},
                {"high_risk_threshold", [&](const string& value) { config_.highRiskThreshold = stoi(value); }},
                {"medium_risk_threshold", [&](const string& value) { config_.mediumRiskThreshold = stoi(value); }}
            };

            for (string line; getline(fin, line);) {
                line = trimStr(line);
                if (line.empty() || line[0] == '#') continue;
                size_t separator = line.find('=');
                if (separator == string::npos) continue;

                string key = trimStr(line.substr(0, separator));
                string value = trimStr(line.substr(separator + 1));
                auto setter = setters.find(key);
                if (setter == setters.end()) continue;

                try {
                    setter->second(value);
                }
                catch (const exception&) {
                    // Ignore malformed values and retain the current setting.
                }
            }
            return true;
        }
        bool saveConfig(const string& path = "") const {
            ofstream f(path.empty() ? configPath_ : path);
            if (!f.is_open()) return false;
            f << "# FraudShield Config\nreporting_limit=" << fixed << setprecision(0) << config_.reportingLimit << "\nstructuring_min_pct=" << config_.structuringMinPct << "\nstructuring_max_pct=" << config_.structuringMaxPct
            << "\nstructuring_min_count=" << config_.structuringMinCount << "\nstructuring_window_hours=" << config_.structuringWindowHours << "\nfan_out_threshold=" << config_.fanOutThreshold << "\nfan_in_threshold=" << config_.fanInThreshold
            << "\nfan_window_minutes=" << config_.fanWindowMinutes << "\nrapid_passthrough_window_minutes=" << config_.rapidPassWindowMinutes << "\nrapid_passthrough_min_amount=" << config_.rapidPassMinAmount
            << "\nrapid_passthrough_ratio_pct=" << config_.rapidPassRatioPct << "\npoints_circular=" << config_.pointsCircular << "\npoints_fan=" << config_.pointsFan << "\npoints_structuring=" << config_.pointsStructuring
            << "\npoints_receiver=" << config_.pointsReceiver << "\npoints_linked_group=" << config_.pointsLinkedGroup << "\npoints_rapid_passthrough=" << config_.pointsRapidPass << "\nhigh_risk_threshold=" << config_.highRiskThreshold << "\nmedium_risk_threshold=" << config_.mediumRiskThreshold << "\n";
            return true;
        }
        bool addAccount(const Account& in, string& err) {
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
            if (accounts_.find(a.id) != accounts_.end()) {
                err = "Account ID exists.";
                return false;
            }
            if (a.balance < 0.0) {
                err = "Negative balance.";
                return false;
            }
            a.resetRiskSignals();
            accounts_.insert_or_assign(a.id, a);
            graph_.ensureNode(a.id);
            reanalyzeAll(false);
            return true;
        }
        bool updateAccount(const Account& in, string& err) {
            Account* ex = mapFind(accounts_, trimStr(in.id));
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
        bool deleteAccount(const string& accId, string& err) {
            string id = trimStr(accId);
            if (!(accounts_.erase(id) > 0)) {
                err = "Account not found.";
                return false;
            }
            vector<Transaction> kept;
            txIds_.clear();
            for (int i = 0; i < transactions_.size(); ++i) if (transactions_[i].fromId != id && transactions_[i].toId != id) {
                kept.push_back(transactions_[i]);
                txIds_.insert_or_assign(transactions_[i].txId, true);
            }
            transactions_ = move(kept);
            reanalyzeAll(true);
            return true;
        }
        const Account* findAccount(const string& id) const {
            return mapFind(accounts_, trimStr(id));
        }
        // Validate and store a transaction, then update analysis incrementally when possible.
        // Out-of-order timestamps trigger a full reanalysis to keep time windows consistent.
        bool addTransaction(const string& txIdIn, const string& fIn, const string& tIn, double amt, const string& tsIn, string& err) {
            string txId = trimStr(txIdIn), fId = trimStr(fIn), tId = trimStr(tIn), ts = trimStr(tsIn);
            if (txId.empty() || txIds_.find(txId) != txIds_.end()) {
                err = txId.empty() ? "Empty Tx ID." : "Duplicate Tx ID.";
                return false;
            }
            if (accounts_.find(fId) == accounts_.end() || accounts_.find(tId) == accounts_.end()) {
                err = "Unknown account.";
                return false;
            }
            if (fId == tId) {
                err = "Self-transfer rejected.";
                return false;
            }
            if (amt <= 0.0 || isnan(amt) || isinf(amt)) {
                err = "Amount must be > 0.";
                return false;
            }
            long long ep = 0;
            if (!parseTimestamp(ts, ep, err)) return false;
            Transaction tx{
                txId, fId, tId, amt, ts, ep, false, ""
            }
            ;
            bool chrono = transactions_.empty() || ep >= transactions_.back().epochSec;
            txIds_.insert_or_assign(txId, true);
            transactions_.push_back(tx);
            if (Account* s = mapFind(accounts_, fId)) s->balance = max(0.0, s->balance - amt);
            if (Account* r = mapFind(accounts_, tId)) r->balance += amt;
            if (chrono) {
                int u = graph_.ensureNode(fId), v = graph_.ensureNode(tId);
                graph_.addEdge(transactions_.back());
                processSlidingWindows(transactions_.back());
                detectCyclesFromEdge(u, v, ts);
                detectLinkedGroups();
                recomputeRiskScores();
            }
            else reanalyzeAll(false);
            return true;
        }
        // Rebuild cost: O(T log T + V + E) due to sorting and graph/window analysis.
        // Alert history is cleared only when resetAlerts is explicitly requested.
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
            vector<string> ids = mapKeys(accounts_);
            for (int i = 0; i < ids.size(); ++i) if (Account* a = mapFind(accounts_, ids[i])) {
                a->resetRiskSignals();
                graph_.ensureNode(a->id);
            }
            if (!transactions_.empty()) {
                sort(transactions_.begin(), transactions_.end(), TxTimeLess{});
                for (int i = 0; i < transactions_.size(); ++i) {
                    transactions_[i].isCycleEdge = false;
                    transactions_[i].flagSummary.clear();
                    int u = graph_.ensureNode(transactions_[i].fromId), v = graph_.ensureNode(transactions_[i].toId);
                    graph_.addEdge(transactions_[i]);
                    processSlidingWindows(transactions_[i]);
                    detectCyclesFromEdge(u, v, transactions_[i].timestampStr);
                }
            }
            detectLinkedGroups();
            recomputeRiskScores();
        }
        const Alert* peekNextAlert() const {
            return alertQueue_.empty() ? nullptr : &alertQueue_.front();
        }
        // Move the oldest pending alert to review history and record enough state to undo it.
        bool reviewNextAlert(const string& dec, const string& note, string& err) {
            Alert cur;
            if (!popOldestAlert(alertQueue_, cur)) {
                err = "No pending alerts.";
                return false;
            }
            static const unordered_set<string> validDecisions = {"CONFIRMED_FRAUD", "DISMISSED", "ESCALATED"};
            if (validDecisions.find(dec) == validDecisions.end()) {
                alertQueue_.push_front(cur);
                err = "Invalid decision.";
                return false;
            }
            Account* a = mapFind(accounts_, cur.accountId);
            undoStack_.push(UndoAction{cur, a ? a->isFrozen : false, dec});
            cur.status = dec;
            cur.investigatorNote = sanitizeCsv(note);
            if (dec == "CONFIRMED_FRAUD" && a) a->isFrozen = true;
            reviewedAlerts_.push_back(cur);
            return true;
        }
        // Restore the most recent review, including the account's previous frozen state.
        bool undoLastReview(string& rid, string& err) {
            UndoAction u;
            if (!undoStack_.pop(u)) {
                err = "Undo stack empty.";
                return false;
            }
            for (size_t i = reviewedAlerts_.size(); i > 0; --i) {
                if (reviewedAlerts_[i - 1].alertId == u.previousAlert.alertId) {
                    reviewedAlerts_.erase(reviewedAlerts_.begin() + static_cast<ptrdiff_t>(i - 1));
                    break;
                }
            }
            if (Account* a = mapFind(accounts_, u.previousAlert.accountId)) a->isFrozen = u.previousAccountFrozen;
            Alert rest = u.previousAlert;
            rest.status = "PENDING";
            alertQueue_.push_front(rest);
            rid = rest.alertId;
            return true;
        }
        // Filtering is O(A); heap insertion/extraction makes ranking O(A log A).
        vector<Account> getRankedAccounts(bool suspOnly = false) const {
            vector<Account> all = mapValues(accounts_), out;
            out.reserve(all.size());
            MaxHeap rankingHeap;
            for (const Account& account : all) {
                if (!suspOnly || account.riskScore > 0) rankingHeap.insert(account);
            }
            Account highestRisk;
            while (rankingHeap.extractMax(highestRisk)) out.push_back(highestRisk);
            return out;
        }
        vector<Transaction> getTransactions() const {
            return transactions_;
        }
        const TransactionGraph& graph() const {
            return graph_;
        }
        vector<DetectedPattern> getPatterns() const {
            return patterns_;
        }
        vector<LinkedGroup> getLinkedGroups() const {
            return linkedGroups_;
        }
        vector<Alert> getPendingAlerts() const {
            return vector<Alert>(alertQueue_.begin(), alertQueue_.end());
        }
        vector<Alert> getReviewedAlerts() const {
            return reviewedAlerts_;
        }
        int accountCount() const {
            return static_cast<int>(accounts_.size());
        }
        int transactionCount() const {
            return static_cast<int>(transactions_.size());
        }
        int pendingAlertCount() const {
            return static_cast<int>(alertQueue_.size());
        }
        int undoCount() const {
            return static_cast<int>(undoStack_.size());
        }
        int highRiskCount() const {
            vector<Account> a = mapValues(accounts_);
            int c = 0;
            for (int i = 0; i < a.size(); ++i) if (a[i].riskLevel == "HIGH") ++c;
            return c;
        }
        int suspiciousAccountCount() const {
            vector<Account> a = mapValues(accounts_);
            int c = 0;
            for (int i = 0; i < a.size(); ++i) if (a[i].riskScore > 0) ++c;
            return c;
        }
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
        // Import valid account rows, count rejected rows, and refresh derived risk information.
        bool loadAccountsFromFile(const string& path, int& loaded, int& skipped, string& err) {
            loaded = skipped = 0;
            ifstream fin(path);
            if (!fin.is_open()) {
                err = "Cannot open: " + path;
                return false;
            }
            for (string line; getline(fin, line);) {
                line = trimStr(line);
                if (line.empty() || line[0] == '#') continue;
                vector<string> c = splitCsvLine(line);
                if (c.size() < 6) {
                    ++skipped;
                    continue;
                }
                if (toLowerStr(c[0]) == "id" || toLowerStr(c[0]) == "account_id") continue;
                Account a;
                a.id = c[0];
                a.name = c[1];
                a.phone = c[2];
                a.address = c[3];
                a.deviceId = c[4];
                try {
                    a.balance = stod(c[5]);
                }
                catch (const exception&) {
                    ++skipped;
                    continue;
                }
                if (c.size() >= 7) {
                    string f = toLowerStr(c[6]);
                    a.isFrozen = (f == "1" || f == "true" || f == "frozen");
                }
                if (a.id.empty() || a.name.empty() || a.balance < 0.0 || accounts_.find(a.id) != accounts_.end()) {
                    ++skipped;
                    continue;
                }
                accounts_.insert_or_assign(a.id, a);
                graph_.ensureNode(a.id);
                ++loaded;
            }
            reanalyzeAll(false);
            return true;
        }
        // Import transactions only when IDs, account references, amounts, and timestamps are valid.
        bool loadTransactionsFromFile(const string& path, int& loaded, int& skipped, vector<string>& errs, string& fatal) {
            loaded = skipped = 0;
            ifstream fin(path);
            if (!fin.is_open()) {
                fatal = "Cannot open: " + path;
                return false;
            }
            int ln = 0;
            for (string line; getline(fin, line);) {
                ++ln;
                line = trimStr(line);
                if (line.empty() || line[0] == '#') continue;
                vector<string> c = splitCsvLine(line);
                if (c.size() < 5) {
                    ++skipped;
                    errs.push_back("Line " + to_string(ln));
                    continue;
                }
                if (toLowerStr(c[0]) == "tx_id" || toLowerStr(c[0]) == "txid") continue;
                double amt = 0.0;
                try {
                    amt = stod(c[3]);
                }
                catch (const exception&) {
                    ++skipped;
                    continue;
                }
                long long ep = 0;
                string tsErr;
                if (c[0].empty() || txIds_.find(c[0]) != txIds_.end() || accounts_.find(c[1]) == accounts_.end() || accounts_.find(c[2]) == accounts_.end() || c[1] == c[2] || amt <= 0.0 || !parseTimestamp(c[4], ep, tsErr)) {
                    ++skipped;
                    errs.push_back("Line " + to_string(ln));
                    continue;
                }
                txIds_.insert_or_assign(c[0], true);
                transactions_.push_back(Transaction{c[0], c[1], c[2], amt, c[4], ep, false, ""});
                ++loaded;
            }
            reanalyzeAll(false);
            return true;
        }
        bool saveAccountsToFile(const string& path) const {
            ofstream f(path);
            if (!f.is_open()) return false;
            f << "# account_id,name,phone,address,device_id,balance,is_frozen\n";
            vector<Account> l = getRankedAccounts(false);
            for (int i = 0; i < l.size(); ++i) f << l[i].id << "," << sanitizeCsv(l[i].name) << "," << sanitizeCsv(l[i].phone) << "," << sanitizeCsv(l[i].address) << "," << sanitizeCsv(l[i].deviceId) << "," << fixed << setprecision(2) << l[i].balance << "," << (l[i].isFrozen ? "1" : "0") << "\n";
            return true;
        }
        bool saveTransactionsToFile(const string& path) const {
            ofstream f(path);
            if (!f.is_open()) return false;
            f << "# tx_id,from_id,to_id,amount,timestamp\n";
            for (int i = 0; i < transactions_.size(); ++i) f << transactions_[i].txId << "," << transactions_[i].fromId << "," << transactions_[i].toId << "," << fixed << setprecision(2) << transactions_[i].amount << "," << transactions_[i].timestampStr << "\n";
            return true;
        }
        bool saveAlertsToFile(const string& path) const {
            ofstream f(path);
            if (!f.is_open()) return false;
            f << "# alert_id,account_id,pattern_type,severity,timestamp,status,details,note\n";
            auto wr = [&](const vector<Alert>& arr) {
                for (int i = 0; i < arr.size(); ++i) f << arr[i].alertId << "," << arr[i].accountId << "," << sanitizeCsv(arr[i].patternType) << "," << arr[i].severity << "," << arr[i].timestampStr << "," << arr[i].status << "," << sanitizeCsv(arr[i].details) << "," << sanitizeCsv(arr[i].investigatorNote) << "\n";
            }
            ;
            wr(vector<Alert>(alertQueue_.begin(), alertQueue_.end()));
            wr(reviewedAlerts_);
            return true;
        }
        // Restore pending and reviewed alerts, while keeping the next generated alert ID unique.
        bool loadAlertsFromFile(const string& path, int& loaded) {
            loaded = 0;
            ifstream fin(path);
            if (!fin.is_open()) return false;
            alertQueue_.clear();
            reviewedAlerts_.clear();
            seenAlerts_.clear();
            int maxN = 0;
            for (string line; getline(fin, line);) {
                line = trimStr(line);
                if (line.empty() || line[0] == '#') continue;
                vector<string> c = splitCsvLine(line);
                if (c.size() < 7 || toLowerStr(c[0]) == "alert_id") continue;
                Alert a{
                    c[0], c[1], c[2], c[3], c[6], c[4], c[5], c.size() >= 8 ? c[7] : ""
                }
                ;
                seenAlerts_.insert_or_assign(a.accountId + "|" + a.patternType, true);
                if (a.status == "PENDING") alertQueue_.push_back(a);
                else reviewedAlerts_.push_back(a);
                if (a.alertId.size() > 4 && a.alertId.substr(0, 4) == "ALT-") {
                    try {
                        maxN = max(maxN, stoi(a.alertId.substr(4)));
                    }
                    catch (const exception&) {
                    }
                }
                ++loaded;
            }
            nextAlertSeq_ = max(nextAlertSeq_, maxN + 1);
            return true;
        }
        bool exportTextReport(const string& path) const {
            ofstream f(path);
            if (!f.is_open()) return false;
            f << "=== FRAUDSHIELD RISK AUDIT REPORT ===\nAccounts: " << accountCount() << " | Suspicious: " << suspiciousAccountCount() << " | High-Risk: " << highRiskCount() << " | Tx: " << transactionCount() << " | Pending: " << pendingAlertCount() << "\n\n-- RISK RANKING --\n";
            vector<Account> rk = getRankedAccounts(false);
            for (int i = 0; i < rk.size(); ++i) f << "#" << (i + 1) << " " << rk[i].id << " (" << rk[i].name << ") " << rk[i].riskScore << "/100 [" << rk[i].riskLevel << "]" << (rk[i].isFrozen ? " [FROZEN]" : "") << "\n";
            f << "\n-- DETECTED PATTERNS --\n";
            for (int i = 0; i < patterns_.size(); ++i) f << "[" << patterns_[i].patternId << "] " << patterns_[i].type << " (+" << patterns_[i].points << ") | " << patterns_[i].description << "\n";
            f << "\n-- LINKED GROUPS --\n";
            for (int i = 0; i < linkedGroups_.size(); ++i) {
                f << "Group #" << linkedGroups_[i].groupId << (linkedGroups_[i].isRisky ? " [RISKY] " : " [WATCH] ");
                for (int j = 0; j < linkedGroups_[i].accountIds.size(); ++j) f << (j ? ", " : "") << linkedGroups_[i].accountIds[j];
                f << "\n";
            }
            return true;
        }
        void generateRealisticDemoDataset() {
            clearAllData();
            // 14 accounts / 22 transactions: small enough for a clean graph, rich enough to show every pattern and every risk tier.
            struct Seed {
                const char *id, *nm, *ph, *ad, *dv;
                double bal;
            }
            s[] = {
                {
                    "ACC-1001","Ayesha Siddiqui","0300-4411220","F-10 Islamabad","DEV-881A",480000
                }
                ,{
                    "ACC-1002","Bilal Ahmed","0321-7788991","G-9/4 Islamabad","DEV-992B",315000
                }
                ,
                {
                    "ACC-1003","Zainab Tariq","0300-4411220","Bahria Ph4 Rwp","DEV-304C",620000
                }
                ,{
                    "ACC-1004","Usman Raza","0300-4411220","F-10 Islamabad","DEV-881A",190000
                }
                ,
                {
                    "ACC-1005","Hamza Malik","0345-6120987","DHA Ph2 Isl","DEV-881A",275000
                }
                ,{
                    "ACC-1006","Sanaullah Khan","0312-9098765","Sat Town Rwp","DEV-512D",890000
                }
                ,
                {
                    "ACC-1007","Mahnoor Fatima","0301-1122334","Blue Area Isl","DEV-617E",540000
                }
                ,{
                    "ACC-1008","Daniyal Qureshi","0312-9098765","Gulberg Lhr","DEV-720F",410000
                }
                ,
                {
                    "ACC-1009","Hira Naveed","0303-3344556","Model Town Lhr","DEV-815G",230000
                }
                ,{
                    "ACC-1010","Kamran Javed","0304-4455667","Clifton Khi","DEV-901H",360000
                }
                ,
                {
                    "ACC-1011","Raza Merchant Hub","0309-9900112","Saddar Comm","DEV-506N",950000
                }
                ,{
                    "ACC-1012","Shell Holding Co","0311-1212121","Ind Zone I-9","DEV-506N",1250000
                }
                ,
                {
                    "ACC-1013","Imran Sheikh","0310-1313131","Johar Town Lhr","DEV-718Q",205000
                }
                ,{
                    "ACC-1014","Sadia Butt","0313-1414141","E-11/2 Isl","DEV-819R",330000
                }
            }
            ;
            for (int i = 0; i < 14; ++i) {
                Account a;
                a.id = s[i].id;
                a.name = s[i].nm;
                a.phone = s[i].ph;
                a.address = s[i].ad;
                a.deviceId = s[i].dv;
                a.balance = s[i].bal;
                accounts_.insert_or_assign(a.id, a);
                graph_.ensureNode(a.id);
            }
            auto ptx = [&](const string& id, const string& fr, const string& to, double amt, const string& ts) {
                long long ep = 0;
                string e;
                if (parseTimestamp(ts, ep, e)) {
                    txIds_.insert_or_assign(id, true);
                    transactions_.push_back(Transaction{id, fr, to, amt, ts, ep, false, ""});
                }
            }
            ;
            // Clean everyday traffic (stays at score 0)
            ptx("TX-1001","ACC-1013","ACC-1014",6500,"2026-11-10 09:40:00");
            // Circular loop + pass-through (HIGH ring)
            ptx("TX-2001","ACC-1001","ACC-1002",85000,"2026-11-10 11:15:00");
            ptx("TX-2002","ACC-1002","ACC-1003",84000,"2026-11-10 11:28:00");
            ptx("TX-2003","ACC-1003","ACC-1001",83000,"2026-11-10 11:42:00");
            ptx("TX-2004","ACC-1001","ACC-1004",80000,"2026-11-10 11:50:00");
            // Structuring just under the reporting limit, via a shell company
            ptx("TX-3001","ACC-1004","ACC-1012",94000,"2026-11-10 12:00:00");
            ptx("TX-3002","ACC-1004","ACC-1011",97500,"2026-11-10 14:15:00");
            ptx("TX-3003","ACC-1004","ACC-1012",98500,"2026-11-10 16:40:00");
            // Rapid pass-through chain: shell -> mule -> cash-out
            ptx("TX-4001","ACC-1012","ACC-1005",96000,"2026-11-10 17:05:00");
            ptx("TX-4002","ACC-1005","ACC-1010",91000,"2026-11-10 17:20:00");
            // The shell company itself keeps splitting just-under-limit payouts (structuring)
            ptx("TX-4003","ACC-1012","ACC-1010",93000,"2026-11-10 17:35:00");
            ptx("TX-4004","ACC-1012","ACC-1009",97000,"2026-11-10 18:40:00");
            // Fan-out: one sender pays 5 different accounts within an hour; Fan-in: 5 senders pay one hub within an hour
            const char* fo[5] = {
                "ACC-1007","ACC-1008","ACC-1009","ACC-1010","ACC-1005"
            }
            ;
            const char* fi[5] = {
                "ACC-1007","ACC-1008","ACC-1009","ACC-1010","ACC-1014"
            }
            ;
            for (int i = 0; i < 5; ++i) {
                ostringstream t1, t2;
                t1 << "2026-11-10 17:" << setw(2) << setfill('0') << (i * 6 + 22) << ":00";
                ptx("TX-500" + to_string(i + 1), "ACC-1006", fo[i], 15000 + i * 500, t1.str());
                t2 << "2026-11-10 18:" << setw(2) << setfill('0') << (i * 5 + 5) << ":00";
                ptx("TX-600" + to_string(i + 1), fi[i], "ACC-1011", 18000 + i * 400, t2.str());
            }
            reanalyzeAll(true);
        }
        // Assemble the project's built-in checks; this function is not invoked during this cleanup.
        static vector<TestResult> runAllUnitTests() {
            vector<TestResult> res;
            auto add = [&](const string& n, bool ok, const string& m) {
                res.push_back(TestResult{n, ok, m});
            }
            ;
            {
                vector<int> a;
                for (int i = 0; i < 50; ++i) a.push_back(i * 2);
                a.erase(a.begin());
                add("vector (Append & Erase)", a.size() == 49 && a[0] == 2 && a.back() == 98, "50 inserts + erase");
            }
            {
                unordered_map<string, int> ht(7);
                for (int i = 0; i < 40; ++i) ht.insert_or_assign("K" + to_string(i), i);
                ht.insert_or_assign("K5", 999);
                add("unordered_map (Insert & Delete)", ht.size() == 40 && ht.at("K5") == 999 && ht.erase("K10") == 1 && ht.find("K10") == ht.end(), "40 keys; average O(1) lookup");
            }
            {
                deque<int> dq;
                dq.push_back(10);
                dq.push_back(20);
                dq.push_front(5);
                bool ok = dq.front() == 5 && dq.back() == 20;
                dq.pop_front();
                dq.pop_back();
                add("std::deque (Both Ends)", ok && dq.front() == 10 && dq.size() == 1, "O(1) front/back ops");
            }
            {
                MaxHeap heap;
                Account first, second, third, fourth;
                first.id = "A"; first.riskScore = 15;
                second.id = "B"; second.riskScore = 90;
                third.id = "C"; third.riskScore = 40;
                fourth.id = "D"; fourth.riskScore = 5;
                heap.insert(first); heap.insert(second); heap.insert(third); heap.insert(fourth);
                Account highest, next, thirdHighest, lowest;
                bool extracted = heap.extractMax(highest) && heap.extractMax(next) &&
                    heap.extractMax(thirdHighest) && heap.extractMax(lowest);
                add("Custom MaxHeap", extracted && highest.riskScore == 90 && next.riskScore == 40 &&
                    thirdHighest.riskScore == 15 && lowest.riskScore == 5, "Insert/extract O(log n); storage O(n)");
            }
            {
                deque<string> q;
                q.push_back("A1");
                q.push_back("A2");
                string f;
                bool ok = popOldestString(q, f) && f == "A1";
                q.push_front("A1");
                stack<int> st;
                st.push(1);
                st.push(2);
                int t = 0;
                add("std::deque FIFO & std::stack LIFO", ok && q.front() == "A1" && (t = st.top(), st.pop(), true) && t == 2, "Queue FIFO + Stack LIFO");
            }
            {
                FraudEngine e;
                string err;
                Account a1;
                a1.id = "A1";
                a1.name = "U1";
                a1.balance = 50000;
                Account a2 = a1;
                a2.id = "A2";
                e.addAccount(a1, err);
                e.addAccount(a2, err);
                bool ok = !e.addTransaction("T1","A1","X",100,"2026-11-10 10:00:00",err) && !e.addTransaction("T2","A1","A1",100,"2026-11-10 10:00:00",err) && !e.addTransaction("T3","A1","A2",-5,"2026-11-10 10:00:00",err) && !e.addTransaction("T4","A1","A2",100,"2026-02-30 10:00:00",err) && e.addTransaction("T5","A1","A2",500,"2026-11-10 10:00:00",err) && !e.addTransaction("T5","A1","A2",500,"2026-11-10 10:05:00",err);
                add("Input Validation & Edge Cases", ok, "Rejected unknown, self, <=0, bad date, dup ID");
            }
            {
                FraudEngine e;
                e.generateRealisticDemoDataset();
                const Account *a1 = e.findAccount("ACC-1001"), *a4 = e.findAccount("ACC-1004"), *a6 = e.findAccount("ACC-1006"), *a15 = e.findAccount("ACC-1011"), *a5 = e.findAccount("ACC-1005");
                int pre = e.pendingAlertCount();
                string err, rid, fid = e.peekNextAlert() ? e.peekNextAlert()->alertId : "";
                bool ok = a1 && a1->hasCircular && a1->hasLinkedGroup && a4 && a4->hasStructuring && a6 && a6->hasFanOut && a15 && a15->hasFanIn && a5 && a5->hasRapidPassThrough && e.reviewNextAlert("CONFIRMED_FRAUD", "ok", err) && e.undoLastReview(rid, err) && rid == fid && e.pendingAlertCount() == pre;
                add("End-to-End Pipeline & Undo", ok, "All 6 patterns + FIFO Queue + LIFO Undo");
            }
            {
                FraudEngine e;
                e.generateRealisticDemoDataset();
                const Account *r7 = e.findAccount("ACC-1007"), *r16 = e.findAccount("ACC-1012"), *r17 = e.findAccount("ACC-1013");
                const int p = e.config().pointsReceiver;
                add("Receiver Scoring", p > 0 && r7 && r7->hasSuspiciousReceipt && r7->riskScore >= p && r16 && r16->hasSuspiciousReceipt && r17 && !r17->hasSuspiciousReceipt && r17->riskScore == 0, "Fan-out/structuring/pass-through receivers scored; clean = 0");
            }
            {
                FraudEngine c;
                string err;
                Account c1;
                c1.id = "C1";
                c1.name = "Clean1";
                c1.balance = 10000;
                Account c2 = c1;
                c2.id = "C2";
                c.addAccount(c1, err);
                c.addAccount(c2, err);
                c.addTransaction("TC1","C1","C2",2500,"2026-11-10 09:00:00",err);
                add("Clean Data (Zero False Positives)", c.suspiciousAccountCount() == 0 && c.pendingAlertCount() == 0, "Normal transfer -> 0 alerts");
            }
            return res;
        }
    }
    ;
}
// namespace fs
