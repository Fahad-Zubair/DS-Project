#pragma once
#include "backend.hpp"

namespace fs {
inline vector<TestResult> FraudEngine::runAllUnitTests() {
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
} // namespace fs
