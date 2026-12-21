QT += core gui widgets network

CONFIG += c++17

TARGET = FraudShield
TEMPLATE = app

HEADERS += \
    backend.hpp \
    max_heap.hpp \
    stack.hpp \
    dbsync.hpp \
    gui.hpp

SOURCES += \
    main.cpp
