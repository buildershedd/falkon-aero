cmake_minimum_required(VERSION 3.18)
project(falkon-aero-setup LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(falkon-aero-setup main.cpp)
target_link_libraries(falkon-aero-setup Qt6::Widgets)
