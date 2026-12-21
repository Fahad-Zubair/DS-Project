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
#include "stack.hpp"

using namespace std;
namespace fs {
    inline string trimStr(const string& text) {
        size_t start = 0, end = text.size();
        while (start < end && (text[start] == ' ' || text[start] == '\t' || text[start] == '\r' || text[start] == '\n')) ++start;
        while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r' || text[end - 1] == '\n')) --end;
        return text.substr(start, end - start);
    }
    inline string toLowerStr(string text) {
        for (size_t index = 0; index < text.size(); ++index) if (text[index] >= 'A' && text[index] <= 'Z') text[index] = static_cast<char>(text[index] - 'A' + 'a');
        return text;
    }
    inline string sanitizeCsv(const string& text) {
        string cleaned;
        cleaned.reserve(text.size());
        for (char ch : text) cleaned += (ch == ',' ? ';' : (ch == '\r' || ch == '\n') ? ' ' : ch);
        return trimStr(cleaned);
    }
    inline string formatMoney(double amount) {
        ostringstream stream;
        stream << fixed << setprecision(0) << amount;
        string digits = stream.str(), sign, grouped;
        if (!digits.empty() && digits[0] == '-') {
            sign = "-";
            digits = digits.substr(1);
        }
        for (int index = static_cast<int>(digits.size()) - 1, count = 0; index >= 0; --index) {
            grouped.insert(grouped.begin(), digits[static_cast<size_t>(index)]);
            if (++count == 3 && index > 0) {
                grouped.insert(grouped.begin(), ',');
                count = 0;
            }
        }
        return "Rs. " + sign + grouped;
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
} // namespace fs

// Account is fully defined before max_heap.hpp because that structure stores
// Account values in its dynamic array.
#include "max_heap.hpp"

namespace fs {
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
        auto found = values.find(key); return found == values.end() ? nullptr : &found->second;
    }
    inline const int* mapFind(const unordered_map<string, int>& values, const string& key) {
        auto found = values.find(key); return found == values.end() ? nullptr : &found->second;
    }
    inline Account* mapFind(unordered_map<string, Account>& values, const string& key) {
        auto found = values.find(key); return found == values.end() ? nullptr : &found->second;
    }
    inline const Account* mapFind(const unordered_map<string, Account>& values, const string& key) {
        auto found = values.find(key); return found == values.end() ? nullptr : &found->second;
    }
    inline vector<int>* mapFind(unordered_map<string, vector<int>>& values, const string& key) {
        auto found = values.find(key); return found == values.end() ? nullptr : &found->second;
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
            if (int* existing = mapFind(idToIdx_, id)) return *existing;
            int index = static_cast<int>(idxToId_.size());
            idToIdx_.insert_or_assign(id, index);
            idxToId_.push_back(id);
            adjOut_.push_back(vector<GraphEdge>());
            return index;
        }
        int getNodeIndex(const string& id) const {
            const int* index = mapFind(idToIdx_, id);
            return index ? *index : -1;
        }
        string getNodeId(int index) const {
            return (index >= 0 && static_cast<size_t>(index) < idxToId_.size()) ? idxToId_[static_cast<size_t>(index)] : "";
        }
        bool addEdge(const Transaction& transaction) {
            int from = getNodeIndex(transaction.fromId), to = getNodeIndex(transaction.toId);
            if (from < 0 || to < 0) return false;
            adjOut_[from].push_back(GraphEdge{transaction.txId, from, to, transaction.fromId, transaction.toId, transaction.amount, transaction.isCycleEdge});
            ++edgeCount_;
            return true;
        }
        // Edge marking scans the adjacency lists: O(E) for the current graph representation.
        void markEdgeAsCycle(const string& txId) {
            for (int node = 0; node < adjOut_.size(); ++node) for (int edge = 0; edge < adjOut_[node].size(); ++edge) if (adjOut_[node][edge].txId == txId) adjOut_[node][edge].isCycleEdge = true;
        }
        const vector<GraphEdge>& outEdges(int node) const {
            return adjOut_[node];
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
            vector<GraphEdge> edges;
            edges.reserve(edgeCount_);
            for (int node = 0; node < adjOut_.size(); ++node) for (int edge = 0; edge < adjOut_[node].size(); ++edge) edges.push_back(adjOut_[node][edge]);
            return edges;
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
    struct TestResult {
        string name;
        bool passed = false;
        string message;
    }
    ;
    inline bool popOldestAlert(deque<Alert>& alerts, Alert& result) {
        if (alerts.empty()) return false;
        result = alerts.front(); alerts.pop_front(); return true;
    }
    inline bool popOldestString(deque<string>& values, string& result) {
        if (values.empty()) return false;
        result = values.front(); values.pop_front(); return true;
    }
    inline bool parseTimestamp(const string& input, long long& outSeconds, string& error) {
        string text = trimStr(input);
        if (text.size() != 19 || text[4] != '-' || text[7] != '-' || (text[10] != ' ' && text[10] != 'T') || text[13] != ':' || text[16] != ':') {
            error = "Must be YYYY-MM-DD HH:MM:SS";
            return false;
        }
        auto readNumber = [&](int start, int length, int& value) {
            value = 0;
            for (int index = 0; index < length; ++index) {
                char digit = text[static_cast<size_t>(start + index)];
                if (digit < '0' || digit > '9') return false;
                value = value * 10 + (digit - '0');
            }
            return true;
        }
        ;
        int year, month, day, hour, minute, second;
        if (!readNumber(0,4,year) || !readNumber(5,2,month) || !readNumber(8,2,day) || !readNumber(11,2,hour) || !readNumber(14,2,minute) || !readNumber(17,2,second)) {
            error = "Non-numeric date";
            return false;
        }
        if (year < 1970 || year > 2100 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 59) {
            error = "Date/time out of range";
            return false;
        }
        int monthDays[] = {
            31, 28 + ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
        }
        ;
        if (day > monthDays[month - 1]) {
            error = "Invalid day for month";
            return false;
        }
        int adjYear = year - (month <= 2 ? 1 : 0), era = (adjYear >= 0 ? adjYear : adjYear - 399) / 400, yearOfEra = adjYear - era * 400;
        int dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1, dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
        outSeconds = (static_cast<long long>(era) * 146097LL + dayOfEra - 719468LL) * 86400LL + hour * 3600LL + minute * 60LL + second;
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
        // Each review saves its previous alert and frozen state. The stack's
        // last-in-first-out order makes Undo restore the most recent review.
        Stack undoStack_;
        int nextAlertSeq_ = 1, nextPatternSeq_ = 1;
        string configPath_ = "fraudshield_config.txt";
        void addFlag(Transaction& transaction, const string& flag) {
            if (transaction.flagSummary.find(flag) == string::npos) {
                if (!transaction.flagSummary.empty()) transaction.flagSummary += "; ";
                transaction.flagSummary += flag;
            }
        }
        void addPatternAndAlert(const string& patternKey, const string& type, const string& accountId, const string& description, const vector<string>& involved, const string& time, int points) {
            if (seenPatterns_.find(patternKey) != seenPatterns_.end()) return;
            seenPatterns_.insert_or_assign(patternKey, true);
            patterns_.push_back(DetectedPattern{"PAT-" + to_string(nextPatternSeq_++), type, accountId, description, involved, time, points});
            if (seenAlerts_.find(accountId + "|" + type) == seenAlerts_.end()) {
                seenAlerts_.insert_or_assign(accountId + "|" + type, true);
                alertQueue_.push_back(Alert{"ALT-" + to_string(nextAlertSeq_++), accountId, type, points >= 40 ? "HIGH" : (points >= 25 ? "MEDIUM" : "LOW"), description, time, "PENDING", ""});
            }
        }
        // Check whether the newly added edge closes a path back to its source.
        // Matching edges are marked so the resulting circular pattern can be scored.
        void detectCyclesFromEdge(int sender, int receiver, const string& time) {
            int nodeCount = graph_.vertexCount();
            if (nodeCount <= 0 || sender < 0 || receiver < 0 || sender == receiver) return;
            vector<int> visited, parent;
            visited.resize(nodeCount, 0);
            parent.resize(nodeCount, -1);
            vector<string> parentTx;
            parentTx.resize(nodeCount, "");
            stack<int> toVisit;
            toVisit.push(receiver);
            visited[receiver] = 1;
            bool found = false;
            while (!toVisit.empty()) {
                int node = toVisit.top();
                toVisit.pop();
                if (node == sender) {
                    found = true;
                    break;
                }
                const vector<GraphEdge>& edges = graph_.outEdges(node);
                for (int index = 0; index < edges.size(); ++index) if (!visited[edges[index].toIdx]) {
                    visited[edges[index].toIdx] = 1;
                    parent[edges[index].toIdx] = node;
                    parentTx[edges[index].toIdx] = edges[index].txId;
                    toVisit.push(edges[index].toIdx);
                }
            }
            if (!found) return;
            stack<string> pathStack;
            vector<string> cycleAccounts, cycleTxIds;
            const vector<GraphEdge>& senderEdges = graph_.outEdges(sender);
            for (size_t index = senderEdges.size(); index > 0; --index) {
                if (senderEdges[index - 1].toIdx == receiver) {
                    cycleTxIds.push_back(senderEdges[index - 1].txId);
                    break;
                }
            }
            for (int node = sender; node != -1 && node != receiver; node = parent[node]) {
                pathStack.push(graph_.getNodeId(node));
                if (!parentTx[node].empty()) cycleTxIds.push_back(parentTx[node]);
            }
            pathStack.push(graph_.getNodeId(receiver));
            pathStack.push(graph_.getNodeId(sender));
            while (!pathStack.empty()) {
                cycleAccounts.push_back(pathStack.top());
                pathStack.pop();
            }
            int cycleLength = static_cast<int>(cycleAccounts.size()) - 1;
            if (cycleLength < 2) return;
            int minPos = 0;
            for (int index = 1; index < cycleLength; ++index) if (cycleAccounts[index] < cycleAccounts[minPos]) minPos = index;
            string signature = "CYCLE:";
            for (int offset = 0; offset < cycleLength; ++offset) signature += (offset ? "->" : "") + cycleAccounts[(minPos + offset) % cycleLength];
            for (int index = 0; index < cycleTxIds.size(); ++index) {
                graph_.markEdgeAsCycle(cycleTxIds[index]);
                for (int txIndex = 0; txIndex < transactions_.size(); ++txIndex) if (transactions_[txIndex].txId == cycleTxIds[index]) {
                    transactions_[txIndex].isCycleEdge = true;
                    addFlag(transactions_[txIndex], "Circular Transfer");
                }
            }
            string pathText;
            for (int index = 0; index < cycleAccounts.size(); ++index) {
                pathText += (index ? " -> " : "") + cycleAccounts[index];
                if (Account* account = mapFind(accounts_, cycleAccounts[index])) account->hasCircular = true;
            }
            addPatternAndAlert(signature, "Circular Transfer", graph_.getNodeId(sender), "Circular loop: " + pathText, cycleAccounts, time, config_.pointsCircular);
        }
        // Update time-based transaction windows and evaluate fan, structuring,
        // rapid pass-through, and suspicious-receipt signals for this transaction.
        // Sliding-window scans are O(W) per transaction, where W is the active window size.
        // deque insertion/removal at either end is O(1); distinct-counterparty lookup is average O(1).
        void processSlidingWindows(Transaction& transaction) {
            Account* sender = mapFind(accounts_, transaction.fromId), * receiver = mapFind(accounts_, transaction.toId);
            if (!sender || !receiver) return;
            long long fanSeconds = config_.fanWindowMinutes * 60LL, structSeconds = config_.structuringWindowHours * 3600LL, passSeconds = config_.rapidPassWindowMinutes * 60LL;
            auto trimPush = [](deque<WindowTx>& window, const WindowTx& item, long long maxAge) {
                while (!window.empty() && (item.epochSec - window.front().epochSec) > maxAge) window.pop_front();
                window.push_back(item);
            }
            ;
            trimPush(sender->outWindow1h, WindowTx{transaction.txId, transaction.toId, transaction.amount, transaction.epochSec}, fanSeconds);
            unordered_map<string, bool> receivers(31);
            vector<WindowTx> outList = vector<WindowTx>(sender->outWindow1h.begin(), sender->outWindow1h.end());
            for (int index = 0; index < outList.size(); ++index) receivers.insert_or_assign(outList[index].counterpartyId, true);
            if (receivers.size() >= config_.fanOutThreshold) {
                for (int index = 0; index < outList.size(); ++index) if (Account* recipient = mapFind(accounts_, outList[index].counterpartyId)) recipient->hasSuspiciousReceipt = true;
                sender->hasFanOut = true;
                addFlag(transaction, "Fan-Out");
                vector<string> involved = mapKeys(receivers);
                involved.push_back(sender->id);
                addPatternAndAlert("FANOUT:" + sender->id, "Fan-Out", sender->id, sender->id + " paid " + to_string(receivers.size()) + " accounts in " + to_string(config_.fanWindowMinutes) + "m", involved, transaction.timestampStr, config_.pointsFan);
            }
            trimPush(receiver->inWindow1h, WindowTx{transaction.txId, transaction.fromId, transaction.amount, transaction.epochSec}, fanSeconds);
            unordered_map<string, bool> senders(31);
            vector<WindowTx> inList = vector<WindowTx>(receiver->inWindow1h.begin(), receiver->inWindow1h.end());
            for (int index = 0; index < inList.size(); ++index) senders.insert_or_assign(inList[index].counterpartyId, true);
            if (senders.size() >= config_.fanInThreshold) {
                receiver->hasFanIn = true;
                addFlag(transaction, "Fan-In");
                vector<string> involved = mapKeys(senders);
                involved.push_back(receiver->id);
                addPatternAndAlert("FANIN:" + receiver->id, "Fan-In", receiver->id, receiver->id + " received from " + to_string(senders.size()) + " accounts in " + to_string(config_.fanWindowMinutes) + "m", involved, transaction.timestampStr, config_.pointsFan);
            }
            trimPush(sender->structWindow24h, WindowTx{transaction.txId, transaction.toId, transaction.amount, transaction.epochSec}, structSeconds);
            double minAmount = config_.reportingLimit * (config_.structuringMinPct / 100.0), maxAmount = config_.reportingLimit * (config_.structuringMaxPct / 100.0);
            vector<WindowTx> structList = vector<WindowTx>(sender->structWindow24h.begin(), sender->structWindow24h.end());
            int nearCount = 0;
            double nearTotal = 0.0;
            for (int index = 0; index < structList.size(); ++index) if (structList[index].amount >= minAmount && structList[index].amount <= maxAmount) {
                ++nearCount;
                nearTotal += structList[index].amount;
            }
            if (nearCount >= config_.structuringMinCount) {
                for (int index = 0; index < structList.size(); ++index) if (structList[index].amount >= minAmount && structList[index].amount <= maxAmount) if (Account* recipient = mapFind(accounts_, structList[index].counterpartyId)) recipient->hasSuspiciousReceipt = true;
                sender->hasStructuring = true;
                addFlag(transaction, "Structuring");
                vector<string> involved;
                involved.push_back(sender->id);
                addPatternAndAlert("STRUCT:" + sender->id, "Structuring", sender->id, sender->id + " made " + to_string(nearCount) + " transfers (" + formatMoney(nearTotal) + ") near " + formatMoney(config_.reportingLimit), involved, transaction.timestampStr, config_.pointsStructuring);
            }
            vector<WindowTx> received = vector<WindowTx>(sender->inWindow1h.begin(), sender->inWindow1h.end());
            double receivedTotal = 0.0;
            string source;
            for (int index = 0; index < received.size(); ++index) if (transaction.epochSec - received[index].epochSec >= 0 && transaction.epochSec - received[index].epochSec <= passSeconds) {
                receivedTotal += received[index].amount;
                if (source.empty()) source = received[index].counterpartyId;
            }
            if (receivedTotal >= config_.rapidPassMinAmount && transaction.amount >= receivedTotal * (config_.rapidPassRatioPct / 100.0)) {
                receiver->hasSuspiciousReceipt = true;
                sender->hasRapidPassThrough = true;
                addFlag(transaction, "Rapid Pass-Through");
                vector<string> involved;
                if (!source.empty()) involved.push_back(source);
                involved.push_back(sender->id);
                involved.push_back(transaction.toId);
                addPatternAndAlert("PASS:" + sender->id, "Rapid Pass-Through", sender->id, sender->id + " received " + formatMoney(receivedTotal) + " and forwarded " + formatMoney(transaction.amount) + " to " + transaction.toId, involved, transaction.timestampStr, config_.pointsRapidPass);
            }
        }
        // Build connected groups: expected O(A + E) with hash indexing; adjacency traversal is O(V + E).
        // Groups are then classified using their size and other detected risk signals.
        void detectLinkedGroups() {
            linkedGroups_.clear();
            vector<string> accountIds = mapKeys(accounts_);
            int accountCount = static_cast<int>(accountIds.size());
            if (accountCount == 0) return;
            unordered_map<string, vector<int>> phoneMap(accountCount * 2 + 7), addressMap(accountCount * 2 + 7), deviceMap(accountCount * 2 + 7);
            auto addAt = [](unordered_map<string, vector<int>>& table, const string& value, int position) {
                string key = toLowerStr(trimStr(value));
                if (key.empty() || key == "-" || key == "n/a") return;
                if (vector<int>* entries = mapFind(table, key)) entries->push_back(position);
                else {
                    vector<int> acc;
                    acc.push_back(position);
                    table.insert_or_assign(key, acc);
                }
            }
            ;
            for (int index = 0; index < accountCount; ++index) if (const Account* acc = mapFind(accounts_, accountIds[index])) {
                addAt(phoneMap, acc->phone, index);
                addAt(addressMap, acc->address, index);
                addAt(deviceMap, acc->deviceId, index);
            }
            vector<vector<int>> links;
            links.resize(accountCount);
            auto connect = [&](const unordered_map<string, vector<int>>& attributeMap) {
                vector<vector<int>> groups = mapValues(attributeMap);
                for (int group = 0; group < groups.size(); ++group) for (int index = 0; index < groups[group].size(); ++index) for (int other = index + 1; other < groups[group].size(); ++other) {
                    int node = groups[group][index], value = groups[group][other];
                    if (find(links[node].begin(), links[node].end(), value) == links[node].end()) links[node].push_back(value);
                    if (find(links[value].begin(), links[value].end(), node) == links[value].end()) links[value].push_back(node);
                }
            }
            ;
            connect(phoneMap);
            connect(addressMap);
            connect(deviceMap);
            vector<int> visited;
            visited.resize(accountCount, 0);
            int nextGroup = 1;
            for (int index = 0; index < accountCount; ++index) {
                if (visited[index] || links[index].empty()) continue;
                LinkedGroup linked;
                linked.groupId = nextGroup++;
                stack<int> toVisit;
                toVisit.push(index);
                visited[index] = 1;
                vector<int> members;
                while (!toVisit.empty()) {
                    int node = toVisit.top();
                    toVisit.pop();
                    members.push_back(node);
                    linked.accountIds.push_back(accountIds[node]);
                    for (int key = 0; key < links[node].size(); ++key) if (!visited[links[node][key]]) {
                        visited[links[node][key]] = 1;
                        toVisit.push(links[node][key]);
                    }
                }
                if (linked.accountIds.size() < 2) continue;
                unordered_map<string, int> phoneCount(13), addressCount(13), deviceCount(13);
                bool otherSig = false, sharedDevice = false, sharedPhone = false, dummy = false;
                auto countValue = [](unordered_map<string, int>& table, const string& raw) {
                    string key = trimStr(raw);
                    if (!key.empty() && key != "-") {
                        int* current = mapFind(table, key);
                        table.insert_or_assign(key, current ? *current + 1 : 1);
                    }
                }
                ;
                for (int member = 0; member < members.size(); ++member) if (const Account* acc = mapFind(accounts_, accountIds[members[member]])) {
                    if (acc->hasCircular || acc->hasFanOut || acc->hasFanIn || acc->hasStructuring || acc->hasRapidPassThrough) otherSig = true;
                    countValue(phoneCount, acc->phone);
                    countValue(addressCount, acc->address);
                    countValue(deviceCount, acc->deviceId);
                }
                auto collect = [&](const unordered_map<string, int>& table, const string& prefix, bool& flag) {
                    vector<string> keys = mapKeys(table);
                    for (int key = 0; key < keys.size(); ++key) if (*mapFind(table, keys[key]) >= 2) {
                        flag = true;
                        linked.sharedAttributes.push_back(prefix + keys[key]);
                    }
                }
                ;
                collect(phoneCount, "Phone: ", sharedPhone);
                collect(addressCount, "Address: ", dummy);
                collect(deviceCount, "Device: ", sharedDevice);
                linked.isRisky = (linked.accountIds.size() >= 3) || sharedDevice || sharedPhone || otherSig;
                for (int member = 0; member < members.size(); ++member) if (Account* acc = mapFind(accounts_, accountIds[members[member]])) {
                    acc->linkedGroupId = linked.groupId;
                    if (linked.isRisky) acc->hasLinkedGroup = true;
                }
                if (linked.isRisky) {
                    string sharedText, accountText;
                    for (int attr = 0; attr < linked.sharedAttributes.size(); ++attr) sharedText += (attr ? ", " : "") + linked.sharedAttributes[attr];
                    for (int acc = 0; acc < linked.accountIds.size(); ++acc) accountText += (acc ? ", " : "") + linked.accountIds[acc];
                    addPatternAndAlert("LINKED:" + to_string(linked.groupId), "Linked Group", linked.accountIds[0], "Group #" + to_string(linked.groupId) + " (" + accountText + ") [" + sharedText + "]", linked.accountIds, transactions_.empty() ? "2026-11-01 00:00:00" : transactions_.back().timestampStr, config_.pointsLinkedGroup);
                }
                linkedGroups_.push_back(linked);
            }
        }
        // Combine the active fraud signals using configured weights and cap the score at 100.
        // Risk recomputation visits each account and its active transaction signals: O(A + T) overall.
        void recomputeRiskScores() {
            vector<string> accountIds = mapKeys(accounts_);
            for (int index = 0; index < accountIds.size(); ++index) if (Account* account = mapFind(accounts_, accountIds[index])) {
                int score = (account->hasCircular ? config_.pointsCircular : 0) + ((account->hasFanOut || account->hasFanIn) ? config_.pointsFan : 0) + (account->hasStructuring ? config_.pointsStructuring : 0) + (account->hasLinkedGroup ? config_.pointsLinkedGroup : 0) + (account->hasRapidPassThrough ? config_.pointsRapidPass : 0) + (account->hasSuspiciousReceipt ? config_.pointsReceiver : 0);
                account->riskScore = min(100, score);
                account->riskLevel = account->riskScore > config_.highRiskThreshold ? "HIGH" : (account->riskScore >= config_.mediumRiskThreshold ? "MEDIUM" : "LOW");
            }
        }
        public:
        const FraudConfig& config() const {
            return config_;
        }
        void setConfig(const FraudConfig& newConfig) {
            config_ = newConfig;
            reanalyzeAll(false);
        }
        // Read key=value settings. Invalid individual values are ignored, preserving defaults.
        bool loadConfig(const string& path = "fraudshield_config.txt") {
            configPath_ = path;
            ifstream file(path);
            if (!file.is_open()) return false;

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

            for (string line; getline(file, line);) {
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
            ofstream file(path.empty() ? configPath_ : path);
            if (!file.is_open()) return false;
            file << "# FraudShield Config\nreporting_limit=" << fixed << setprecision(0) << config_.reportingLimit << "\nstructuring_min_pct=" << config_.structuringMinPct << "\nstructuring_max_pct=" << config_.structuringMaxPct
            << "\nstructuring_min_count=" << config_.structuringMinCount << "\nstructuring_window_hours=" << config_.structuringWindowHours << "\nfan_out_threshold=" << config_.fanOutThreshold << "\nfan_in_threshold=" << config_.fanInThreshold
            << "\nfan_window_minutes=" << config_.fanWindowMinutes << "\nrapid_passthrough_window_minutes=" << config_.rapidPassWindowMinutes << "\nrapid_passthrough_min_amount=" << config_.rapidPassMinAmount
            << "\nrapid_passthrough_ratio_pct=" << config_.rapidPassRatioPct << "\npoints_circular=" << config_.pointsCircular << "\npoints_fan=" << config_.pointsFan << "\npoints_structuring=" << config_.pointsStructuring
            << "\npoints_receiver=" << config_.pointsReceiver << "\npoints_linked_group=" << config_.pointsLinkedGroup << "\npoints_rapid_passthrough=" << config_.pointsRapidPass << "\nhigh_risk_threshold=" << config_.highRiskThreshold << "\nmedium_risk_threshold=" << config_.mediumRiskThreshold << "\n";
            return true;
        }
        bool addAccount(const Account& input, string& error) {
            Account account = input;
            account.id = trimStr(account.id);
            account.name = sanitizeCsv(account.name);
            account.phone = sanitizeCsv(account.phone);
            account.address = sanitizeCsv(account.address);
            account.deviceId = sanitizeCsv(account.deviceId);
            if (account.id.empty() || account.name.empty()) {
                error = "ID and Name required.";
                return false;
            }
            if (accounts_.find(account.id) != accounts_.end()) {
                error = "Account ID exists.";
                return false;
            }
            if (account.balance < 0.0) {
                error = "Negative balance.";
                return false;
            }
            account.resetRiskSignals();
            accounts_.insert_or_assign(account.id, account);
            graph_.ensureNode(account.id);
            reanalyzeAll(false);
            return true;
        }
        bool updateAccount(const Account& input, string& error) {
            Account* existing = mapFind(accounts_, trimStr(input.id));
            if (!existing) {
                error = "Account not found.";
                return false;
            }
            if (trimStr(input.name).empty() || input.balance < 0.0) {
                error = "Invalid name or balance.";
                return false;
            }
            existing->name = sanitizeCsv(input.name);
            existing->phone = sanitizeCsv(input.phone);
            existing->address = sanitizeCsv(input.address);
            existing->deviceId = sanitizeCsv(input.deviceId);
            existing->balance = input.balance;
            existing->isFrozen = input.isFrozen;
            reanalyzeAll(false);
            return true;
        }
        bool deleteAccount(const string& accountId, string& error) {
            string id = trimStr(accountId);
            if (!(accounts_.erase(id) > 0)) {
                error = "Account not found.";
                return false;
            }
            vector<Transaction> kept;
            txIds_.clear();
            for (int index = 0; index < transactions_.size(); ++index) if (transactions_[index].fromId != id && transactions_[index].toId != id) {
                kept.push_back(transactions_[index]);
                txIds_.insert_or_assign(transactions_[index].txId, true);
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
        bool addTransaction(const string& rawTxId, const string& rawFrom, const string& rawTo, double amount, const string& rawTime, string& error) {
            string txId = trimStr(rawTxId), fromId = trimStr(rawFrom), toId = trimStr(rawTo), time = trimStr(rawTime);
            if (txId.empty() || txIds_.find(txId) != txIds_.end()) {
                error = txId.empty() ? "Empty Tx ID." : "Duplicate Tx ID.";
                return false;
            }
            if (accounts_.find(fromId) == accounts_.end() || accounts_.find(toId) == accounts_.end()) {
                error = "Unknown account.";
                return false;
            }
            if (fromId == toId) {
                error = "Self-transfer rejected.";
                return false;
            }
            if (amount <= 0.0 || isnan(amount) || isinf(amount)) {
                error = "Amount must be > 0.";
                return false;
            }
            long long seconds = 0;
            if (!parseTimestamp(time, seconds, error)) return false;
            Transaction transaction{
                txId, fromId, toId, amount, time, seconds, false, ""
            }
            ;
            bool inOrder = transactions_.empty() || seconds >= transactions_.back().epochSec;
            txIds_.insert_or_assign(txId, true);
            transactions_.push_back(transaction);
            if (Account* sender = mapFind(accounts_, fromId)) sender->balance = max(0.0, sender->balance - amount);
            if (Account* receiver = mapFind(accounts_, toId)) receiver->balance += amount;
            if (inOrder) {
                int from = graph_.ensureNode(fromId), to = graph_.ensureNode(toId);
                graph_.addEdge(transactions_.back());
                processSlidingWindows(transactions_.back());
                detectCyclesFromEdge(from, to, time);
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
            vector<string> accountIds = mapKeys(accounts_);
            for (int index = 0; index < accountIds.size(); ++index) if (Account* account = mapFind(accounts_, accountIds[index])) {
                account->resetRiskSignals();
                graph_.ensureNode(account->id);
            }
            if (!transactions_.empty()) {
                sort(transactions_.begin(), transactions_.end(), TxTimeLess{});
                for (int index = 0; index < transactions_.size(); ++index) {
                    transactions_[index].isCycleEdge = false;
                    transactions_[index].flagSummary.clear();
                    int from = graph_.ensureNode(transactions_[index].fromId), to = graph_.ensureNode(transactions_[index].toId);
                    graph_.addEdge(transactions_[index]);
                    processSlidingWindows(transactions_[index]);
                    detectCyclesFromEdge(from, to, transactions_[index].timestampStr);
                }
            }
            detectLinkedGroups();
            recomputeRiskScores();
        }
        const Alert* peekNextAlert() const {
            return alertQueue_.empty() ? nullptr : &alertQueue_.front();
        }
        // Move the oldest pending alert to review history and record enough state to undo it.
        bool reviewNextAlert(const string& decision, const string& note, string& error) {
            Alert alert;
            if (!popOldestAlert(alertQueue_, alert)) {
                error = "No pending alerts.";
                return false;
            }
            static const unordered_set<string> validDecisions = {"CONFIRMED_FRAUD", "DISMISSED", "ESCALATED"};
            if (validDecisions.find(decision) == validDecisions.end()) {
                alertQueue_.push_front(alert);
                error = "Invalid decision.";
                return false;
            }
            Account* account = mapFind(accounts_, alert.accountId);
            undoStack_.push(UndoAction{alert, account ? account->isFrozen : false, decision});
            alert.status = decision;
            alert.investigatorNote = sanitizeCsv(note);
            if (decision == "CONFIRMED_FRAUD" && account) account->isFrozen = true;
            reviewedAlerts_.push_back(alert);
            return true;
        }
        // Restore the most recent review, including the account's previous frozen state.
        bool undoLastReview(string& restoredId, string& error) {
            UndoAction lastAction;
            if (!undoStack_.pop(lastAction)) {
                error = "Undo stack empty.";
                return false;
            }
            for (size_t index = reviewedAlerts_.size(); index > 0; --index) {
                if (reviewedAlerts_[index - 1].alertId == lastAction.previousAlert.alertId) {
                    reviewedAlerts_.erase(reviewedAlerts_.begin() + static_cast<ptrdiff_t>(index - 1));
                    break;
                }
            }
            if (Account* account = mapFind(accounts_, lastAction.previousAlert.accountId)) account->isFrozen = lastAction.previousAccountFrozen;
            Alert restored = lastAction.previousAlert;
            restored.status = "PENDING";
            alertQueue_.push_front(restored);
            restoredId = restored.alertId;
            return true;
        }
        // Filtering is O(A); heap insertion/extraction makes ranking O(A log A).
        // MaxHeap stores Accounts and places the highest risk account at root.
        vector<Account> getRankedAccounts(bool suspiciousOnly = false) const {
            vector<Account> ranked;
            ranked.reserve(accounts_.size());
            MaxHeap rankingHeap;
            // Insert eligible accounts, then repeatedly remove the highest risk.
            for (const auto& entry : accounts_) {
                const Account& account = entry.second;
                if (!suspiciousOnly || account.riskScore > 0) rankingHeap.insert(account);
            }
            Account highestRisk;
            while (rankingHeap.extractMax(highestRisk)) ranked.push_back(highestRisk);
            return ranked;
        }
        const vector<Transaction>& getTransactions() const {
            return transactions_;
        }
        const TransactionGraph& graph() const {
            return graph_;
        }
        const vector<DetectedPattern>& getPatterns() const {
            return patterns_;
        }
        const vector<LinkedGroup>& getLinkedGroups() const {
            return linkedGroups_;
        }
        const deque<Alert>& getPendingAlerts() const {
            return alertQueue_;
        }
        const vector<Alert>& getReviewedAlerts() const {
            return reviewedAlerts_;
        }
        const unordered_map<string, Account>& getAccounts() const {
            return accounts_;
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
            int count = 0;
            for (const auto& entry : accounts_) if (entry.second.riskLevel == "HIGH") ++count;
            return count;
        }
        int suspiciousAccountCount() const {
            int count = 0;
            for (const auto& entry : accounts_) if (entry.second.riskScore > 0) ++count;
            return count;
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
        bool loadAccountsFromFile(const string& path, int& loaded, int& skipped, string& error) {
            loaded = skipped = 0;
            ifstream file(path);
            if (!file.is_open()) {
                error = "Cannot open: " + path;
                return false;
            }
            for (string line; getline(file, line);) {
                line = trimStr(line);
                if (line.empty() || line[0] == '#') continue;
                vector<string> fields = splitCsvLine(line);
                if (fields.size() < 6) {
                    ++skipped;
                    continue;
                }
                if (toLowerStr(fields[0]) == "id" || toLowerStr(fields[0]) == "account_id") continue;
                Account account;
                account.id = fields[0];
                account.name = fields[1];
                account.phone = fields[2];
                account.address = fields[3];
                account.deviceId = fields[4];
                try {
                    account.balance = stod(fields[5]);
                }
                catch (const exception&) {
                    ++skipped;
                    continue;
                }
                if (fields.size() >= 7) {
                    string f = toLowerStr(fields[6]);
                    account.isFrozen = (f == "1" || f == "true" || f == "frozen");
                }
                if (account.id.empty() || account.name.empty() || account.balance < 0.0 || accounts_.find(account.id) != accounts_.end()) {
                    ++skipped;
                    continue;
                }
                accounts_.insert_or_assign(account.id, account);
                graph_.ensureNode(account.id);
                ++loaded;
            }
            reanalyzeAll(false);
            return true;
        }
        // Import transactions only when IDs, account references, amounts, and timestamps are valid.
        bool loadTransactionsFromFile(const string& path, int& loaded, int& skipped, vector<string>& errors, string& fatal) {
            loaded = skipped = 0;
            ifstream file(path);
            if (!file.is_open()) {
                fatal = "Cannot open: " + path;
                return false;
            }
            int lineNo = 0;
            for (string line; getline(file, line);) {
                ++lineNo;
                line = trimStr(line);
                if (line.empty() || line[0] == '#') continue;
                vector<string> fields = splitCsvLine(line);
                if (fields.size() < 5) {
                    ++skipped;
                    errors.push_back("Line " + to_string(lineNo));
                    continue;
                }
                if (toLowerStr(fields[0]) == "tx_id" || toLowerStr(fields[0]) == "txid") continue;
                double amount = 0.0;
                try {
                    amount = stod(fields[3]);
                }
                catch (const exception&) {
                    ++skipped;
                    continue;
                }
                long long seconds = 0;
                string tsErr;
                if (fields[0].empty() || txIds_.find(fields[0]) != txIds_.end() || accounts_.find(fields[1]) == accounts_.end() || accounts_.find(fields[2]) == accounts_.end() || fields[1] == fields[2] || amount <= 0.0 || !parseTimestamp(fields[4], seconds, tsErr)) {
                    ++skipped;
                    errors.push_back("Line " + to_string(lineNo));
                    continue;
                }
                txIds_.insert_or_assign(fields[0], true);
                transactions_.push_back(Transaction{fields[0], fields[1], fields[2], amount, fields[4], seconds, false, ""});
                ++loaded;
            }
            reanalyzeAll(false);
            return true;
        }
        bool saveAccountsToFile(const string& path) const {
            ofstream file(path);
            if (!file.is_open()) return false;
            file << "# account_id,name,phone,address,device_id,balance,is_frozen\n";
            vector<Account> accountList = getRankedAccounts(false);
            for (int index = 0; index < accountList.size(); ++index) file << accountList[index].id << "," << sanitizeCsv(accountList[index].name) << "," << sanitizeCsv(accountList[index].phone) << "," << sanitizeCsv(accountList[index].address) << "," << sanitizeCsv(accountList[index].deviceId) << "," << fixed << setprecision(2) << accountList[index].balance << "," << (accountList[index].isFrozen ? "1" : "0") << "\n";
            return true;
        }
        bool saveTransactionsToFile(const string& path) const {
            ofstream file(path);
            if (!file.is_open()) return false;
            file << "# tx_id,from_id,to_id,amount,timestamp\n";
            for (int index = 0; index < transactions_.size(); ++index) file << transactions_[index].txId << "," << transactions_[index].fromId << "," << transactions_[index].toId << "," << fixed << setprecision(2) << transactions_[index].amount << "," << transactions_[index].timestampStr << "\n";
            return true;
        }
        bool saveAlertsToFile(const string& path) const {
            ofstream file(path);
            if (!file.is_open()) return false;
            file << "# alert_id,account_id,pattern_type,severity,timestamp,status,details,note\n";
            auto writeAlerts = [&](const vector<Alert>& alerts) {
                for (int index = 0; index < alerts.size(); ++index) file << alerts[index].alertId << "," << alerts[index].accountId << "," << sanitizeCsv(alerts[index].patternType) << "," << alerts[index].severity << "," << alerts[index].timestampStr << "," << alerts[index].status << "," << sanitizeCsv(alerts[index].details) << "," << sanitizeCsv(alerts[index].investigatorNote) << "\n";
            }
            ;
            writeAlerts(vector<Alert>(alertQueue_.begin(), alertQueue_.end()));
            writeAlerts(reviewedAlerts_);
            return true;
        }
        // Restore pending and reviewed alerts, while keeping the next generated alert ID unique.
        bool loadAlertsFromFile(const string& path, int& loaded) {
            loaded = 0;
            ifstream file(path);
            if (!file.is_open()) return false;
            alertQueue_.clear();
            reviewedAlerts_.clear();
            seenAlerts_.clear();
            int highestId = 0;
            for (string line; getline(file, line);) {
                line = trimStr(line);
                if (line.empty() || line[0] == '#') continue;
                vector<string> fields = splitCsvLine(line);
                if (fields.size() < 7 || toLowerStr(fields[0]) == "alert_id") continue;
                Alert alert{
                    fields[0], fields[1], fields[2], fields[3], fields[6], fields[4], fields[5], fields.size() >= 8 ? fields[7] : ""
                }
                ;
                seenAlerts_.insert_or_assign(alert.accountId + "|" + alert.patternType, true);
                if (alert.status == "PENDING") alertQueue_.push_back(alert);
                else reviewedAlerts_.push_back(alert);
                if (alert.alertId.size() > 4 && alert.alertId.substr(0, 4) == "ALT-") {
                    try {
                        highestId = max(highestId, stoi(alert.alertId.substr(4)));
                    }
                    catch (const exception&) {
                    }
                }
                ++loaded;
            }
            nextAlertSeq_ = max(nextAlertSeq_, highestId + 1);
            return true;
        }
        bool exportTextReport(const string& path) const {
            ofstream file(path);
            if (!file.is_open()) return false;
            file << "=== FRAUDSHIELD RISK AUDIT REPORT ===\nAccounts: " << accountCount() << " | Suspicious: " << suspiciousAccountCount() << " | High-Risk: " << highRiskCount() << " | Tx: " << transactionCount() << " | Pending: " << pendingAlertCount() << "\n\n-- RISK RANKING --\n";
            vector<Account> ranked = getRankedAccounts(false);
            for (int index = 0; index < ranked.size(); ++index) file << "#" << (index + 1) << " " << ranked[index].id << " (" << ranked[index].name << ") " << ranked[index].riskScore << "/100 [" << ranked[index].riskLevel << "]" << (ranked[index].isFrozen ? " [FROZEN]" : "") << "\n";
            file << "\n-- DETECTED PATTERNS --\n";
            for (int index = 0; index < patterns_.size(); ++index) file << "[" << patterns_[index].patternId << "] " << patterns_[index].type << " (+" << patterns_[index].points << ") | " << patterns_[index].description << "\n";
            file << "\n-- LINKED GROUPS --\n";
            for (int index = 0; index < linkedGroups_.size(); ++index) {
                file << "Group #" << linkedGroups_[index].groupId << (linkedGroups_[index].isRisky ? " [RISKY] " : " [WATCH] ");
                for (int item = 0; item < linkedGroups_[index].accountIds.size(); ++item) file << (item ? ", " : "") << linkedGroups_[index].accountIds[item];
                file << "\n";
            }
            return true;
        }
        void generateRealisticDemoDataset() {
            clearAllData();
            // 14 accounts / 22 transactions: small enough for a clean graph, rich enough to show every pattern and every risk tier.
            struct Seed {
                const char *id, *name, *phone, *address, *device;
                double balance;
            }
            seeds[] = {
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
            for (int index = 0; index < 14; ++index) {
                Account account;
                account.id = seeds[index].id;
                account.name = seeds[index].name;
                account.phone = seeds[index].phone;
                account.address = seeds[index].address;
                account.deviceId = seeds[index].device;
                account.balance = seeds[index].balance;
                accounts_.insert_or_assign(account.id, account);
                graph_.ensureNode(account.id);
            }
            auto addSample = [&](const string& id, const string& from, const string& to, double amount, const string& time) {
                long long seconds = 0;
                string error;
                if (parseTimestamp(time, seconds, error)) {
                    txIds_.insert_or_assign(id, true);
                    transactions_.push_back(Transaction{id, from, to, amount, time, seconds, false, ""});
                }
            }
            ;
            // Clean everyday traffic (stays at score 0)
            addSample("TX-1001","ACC-1013","ACC-1014",6500,"2026-11-10 09:40:00");
            // Circular loop + pass-through (HIGH ring)
            addSample("TX-2001","ACC-1001","ACC-1002",85000,"2026-11-10 11:15:00");
            addSample("TX-2002","ACC-1002","ACC-1003",84000,"2026-11-10 11:28:00");
            addSample("TX-2003","ACC-1003","ACC-1001",83000,"2026-11-10 11:42:00");
            addSample("TX-2004","ACC-1001","ACC-1004",80000,"2026-11-10 11:50:00");
            // Structuring just under the reporting limit, via a shell company
            addSample("TX-3001","ACC-1004","ACC-1012",94000,"2026-11-10 12:00:00");
            addSample("TX-3002","ACC-1004","ACC-1011",97500,"2026-11-10 14:15:00");
            addSample("TX-3003","ACC-1004","ACC-1012",98500,"2026-11-10 16:40:00");
            // Rapid pass-through chain: shell -> mule -> cash-out
            addSample("TX-4001","ACC-1012","ACC-1005",96000,"2026-11-10 17:05:00");
            addSample("TX-4002","ACC-1005","ACC-1010",91000,"2026-11-10 17:20:00");
            // The shell company itself keeps splitting just-under-limit payouts (structuring)
            addSample("TX-4003","ACC-1012","ACC-1010",93000,"2026-11-10 17:35:00");
            addSample("TX-4004","ACC-1012","ACC-1009",97000,"2026-11-10 18:40:00");
            // Fan-out: one sender pays 5 different accounts within an hour; Fan-in: 5 senders pay one hub within an hour
            const char* receivers[5] = {
                "ACC-1007","ACC-1008","ACC-1009","ACC-1010","ACC-1005"
            }
            ;
            const char* senders[5] = {
                "ACC-1007","ACC-1008","ACC-1009","ACC-1010","ACC-1014"
            }
            ;
            for (int index = 0; index < 5; ++index) {
                ostringstream outTime, inTime;
                outTime << "2026-11-10 17:" << setw(2) << setfill('0') << (index * 6 + 22) << ":00";
                addSample("TX-500" + to_string(index + 1), "ACC-1006", receivers[index], 15000 + index * 500, outTime.str());
                inTime << "2026-11-10 18:" << setw(2) << setfill('0') << (index * 5 + 5) << ":00";
                addSample("TX-600" + to_string(index + 1), senders[index], "ACC-1011", 18000 + index * 400, inTime.str());
            }
            reanalyzeAll(true);
        }
        // Assemble the project's built-in checks; this function is not invoked during this cleanup.
        static vector<TestResult> runAllUnitTests() {
            vector<TestResult> results;
            auto add = [&](const string& name, bool passed, const string& message) {
                results.push_back(TestResult{name, passed, message});
            }
            ;
            {
                vector<int> values;
                for (int index = 0; index < 50; ++index) values.push_back(index * 2);
                values.erase(values.begin());
                add("vector (Append & Erase)", values.size() == 49 && values[0] == 2 && values.back() == 98, "50 inserts + erase");
            }
            {
                unordered_map<string, int> table(7);
                for (int index = 0; index < 40; ++index) table.insert_or_assign("K" + to_string(index), index);
                table.insert_or_assign("K5", 999);
                add("unordered_map (Insert & Delete)", table.size() == 40 && table.at("K5") == 999 && table.erase("K10") == 1 && table.find("K10") == table.end(), "40 keys; average O(1) lookup");
            }
            {
                deque<int> numbers;
                numbers.push_back(10);
                numbers.push_back(20);
                numbers.push_front(5);
                bool passed = numbers.front() == 5 && numbers.back() == 20;
                numbers.pop_front();
                numbers.pop_back();
                add("std::deque (Both Ends)", passed && numbers.front() == 10 && numbers.size() == 1, "O(1) front/back ops");
            }
            {
                // Exercise the same account comparator used by the live leaderboard.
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
                deque<string> queue;
                queue.push_back("A1");
                queue.push_back("A2");
                string front;
                bool passed = popOldestString(queue, front) && front == "A1";
                queue.push_front("A1");
                stack<int> numberStack;
                numberStack.push(1);
                numberStack.push(2);
                int topValue = 0;
                add("std::deque FIFO & std::stack LIFO", passed && queue.front() == "A1" && (topValue = numberStack.top(), numberStack.pop(), true) && topValue == 2, "Queue FIFO + Stack LIFO");
            }
            {
                FraudEngine engine;
                string error;
                Account acc1;
                acc1.id = "A1";
                acc1.name = "U1";
                acc1.balance = 50000;
                Account acc2 = acc1;
                acc2.id = "A2";
                engine.addAccount(acc1, error);
                engine.addAccount(acc2, error);
                bool passed = !engine.addTransaction("T1","A1","X",100,"2026-11-10 10:00:00",error) && !engine.addTransaction("T2","A1","A1",100,"2026-11-10 10:00:00",error) && !engine.addTransaction("T3","A1","A2",-5,"2026-11-10 10:00:00",error) && !engine.addTransaction("T4","A1","A2",100,"2026-02-30 10:00:00",error) && engine.addTransaction("T5","A1","A2",500,"2026-11-10 10:00:00",error) && !engine.addTransaction("T5","A1","A2",500,"2026-11-10 10:05:00",error);
                add("Input Validation & Edge Cases", passed, "Rejected unknown, self, <=0, bad date, dup ID");
            }
            {
                FraudEngine engine;
                engine.generateRealisticDemoDataset();
                const Account *acc1 = engine.findAccount("ACC-1001"), *acc4 = engine.findAccount("ACC-1004"), *acc6 = engine.findAccount("ACC-1006"), *acc11 = engine.findAccount("ACC-1011"), *acc5 = engine.findAccount("ACC-1005");
                int pendingBefore = engine.pendingAlertCount();
                string error, restoredId, firstId = engine.peekNextAlert() ? engine.peekNextAlert()->alertId : "";
                bool passed = acc1 && acc1->hasCircular && acc1->hasLinkedGroup && acc4 && acc4->hasStructuring && acc6 && acc6->hasFanOut && acc11 && acc11->hasFanIn && acc5 && acc5->hasRapidPassThrough && engine.reviewNextAlert("CONFIRMED_FRAUD", "ok", error) && engine.undoLastReview(restoredId, error) && restoredId == firstId && engine.pendingAlertCount() == pendingBefore;
                add("End-to-End Pipeline & Undo", passed, "All 6 patterns + FIFO Queue + LIFO Undo");
            }
            {
                FraudEngine engine;
                engine.generateRealisticDemoDataset();
                const Account *acc7 = engine.findAccount("ACC-1007"), *acc12 = engine.findAccount("ACC-1012"), *acc13 = engine.findAccount("ACC-1013");
                const int points = engine.config().pointsReceiver;
                add("Receiver Scoring", points > 0 && acc7 && acc7->hasSuspiciousReceipt && acc7->riskScore >= points && acc12 && acc12->hasSuspiciousReceipt && acc13 && !acc13->hasSuspiciousReceipt && acc13->riskScore == 0, "Fan-out/structuring/pass-through receivers scored; clean = 0");
            }
            {
                FraudEngine cleanEngine;
                string error;
                Account cleanA;
                cleanA.id = "C1";
                cleanA.name = "Clean1";
                cleanA.balance = 10000;
                Account cleanB = cleanA;
                cleanB.id = "C2";
                cleanEngine.addAccount(cleanA, error);
                cleanEngine.addAccount(cleanB, error);
                cleanEngine.addTransaction("TC1","C1","C2",2500,"2026-11-10 09:00:00",error);
                add("Clean Data (Zero False Positives)", cleanEngine.suspiciousAccountCount() == 0 && cleanEngine.pendingAlertCount() == 0, "Normal transfer -> 0 alerts");
            }
            return results;
        }
    }
    ;
}
// namespace fs
