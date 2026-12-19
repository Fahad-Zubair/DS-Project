FraudShield — Smart Banking Fraud Detection & Risk Alert System

Course: Data Structures Lab (BSCS-III, Section C) — Air University, Islamabad
Submitted to: Dr. Earum Mushtaq
Group Members: Fahad Zubair (2501294), Muhammad Hassan Farooq (2501351), Muhammad Hassan Khan (2501243)

Compact 3-File C++17 Architecture (<500 lines per file)
backend.hpp — Custom data structures (DynArray, Stack, Queue, Deque, HashTable, MaxHeap, TransactionGraph) with zero STL containers, 5-stage fraud pipeline, .txt storage, report export, and unit tests.
gui.hpp — Qt 6 Widgets dark SOC GUI (FraudShieldWindow, interactive NetworkGraphWidget, dialogs).
main.cpp — Launches Qt 6 GUI (or runs unit tests with --test).
Build & Run
powershell
cmake -B build -G "Ninja" -DCMAKE_PREFIX_PATH="C:\Qt\6.12.1\mingw_64"
cmake --build build
.\build\FraudShield.exe --test
.\build\FraudShield.exe