cmake_minimum_required(VERSION 3.16)
project(FraudShield LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

qt_add_executable(FraudShield
    main.cpp
    gui.hpp
    backend.hpp
    backend_demo.hpp
    backend_tests.hpp
    max_heap.hpp
    stack.hpp
    dbsync.hpp
)

target_link_libraries(FraudShield PRIVATE Qt6::Widgets Qt6::Network)

if(MSVC)
    target_compile_options(FraudShield PRIVATE /W4 /utf-8 /permissive-)
    target_compile_definitions(FraudShield PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    target_compile_options(FraudShield PRIVATE -Wall -Wextra)
endif()

if(WIN32 AND TARGET Qt6::windeployqt)
    add_custom_command(TARGET FraudShield POST_BUILD
        COMMAND Qt6::windeployqt --no-translations "$<TARGET_FILE:FraudShield>"
        COMMENT "Running windeployqt")
endif()
