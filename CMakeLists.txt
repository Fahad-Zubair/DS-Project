cmake_minimum_required(VERSION 3.16)
project(FraudShield LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

qt_add_executable(FraudShield
    main.cpp
    gui.hpp
    backend.hpp
)

target_link_libraries(FraudShield PRIVATE Qt6::Widgets)

if(WIN32)
    target_compile_options(FraudShield PRIVATE -Wall -Wextra)
endif()
