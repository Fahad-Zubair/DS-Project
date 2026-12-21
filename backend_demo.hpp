#pragma once
#include "backend.hpp"

namespace fs {
inline void FraudEngine::generateRealisticDemoDataset() {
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
} // namespace fs
