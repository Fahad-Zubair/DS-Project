# FraudShield

FraudShield is a C++17 and Qt 6 desktop application for exploring bank transactions, flagging suspicious activity, and reviewing fraud alerts.

## Project files

- `backend.hpp` contains account and transaction models, the transaction graph, fraud analysis, file persistence, and the backend API. Most storage uses standard library containers.
- `backend_demo.hpp` defines the built-in dataset, and `backend_tests.hpp` defines the checks run with `--test`.
- `stack.hpp` implements the undo history stack for alert reviews.
- `max_heap.hpp` implements account ranking by risk score.
- `gui.hpp` contains the Qt interface, including the interactive transaction graph and dashboard.
- `dbsync.hpp` contains the optional HTTP client for loading and saving data through the configured remote service.
- `main.cpp` starts the desktop application or runs backend checks with `--test`.
- `data/` contains the local account, transaction, and alert files loaded by the app.

## Build

Install Qt 6 with the Widgets and Network modules and CMake. Configure `CMAKE_PREFIX_PATH` to the Qt installation if CMake cannot locate Qt automatically.

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:\Qt\<version>\<kit>"
cmake --build build
```

Run the application with `build\FraudShield.exe`. Run the included backend checks with `build\FraudShield.exe --test`.

## Local data

The app reads and writes `data/accounts.txt`, `data/transactions.txt`, and `data/alerts.txt`, plus `fraudshield_config.txt` for detection settings. The startup code searches upward from the executable directory for the project data/config files.

## Optional remote database

The Storage page can load from or save to the configured remote service. Create `fraudshield_db.txt` beside the app configuration with `host`, `port`, and `token` values. See [SETUP.md](SETUP.md) for the server setup notes.

## Interface

The Qt interface uses a white and black high contrast theme, with separate colors for risk levels and alerts.
