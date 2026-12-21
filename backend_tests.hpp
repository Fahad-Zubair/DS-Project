#pragma once
#include "backend.hpp"

namespace fs {
inline vector<TestResult> FraudEngine::runAllUnitTests() {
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
} // namespace fs
