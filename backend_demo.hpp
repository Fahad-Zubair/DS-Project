#pragma once
#include "backend.hpp"

namespace fs {
inline void FraudEngine::generateRealisticDemoDataset() {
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
} // namespace fs
