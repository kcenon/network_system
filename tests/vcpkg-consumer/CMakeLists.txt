cmake_minimum_required(VERSION 3.24)
project(network_system_vcpkg_consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(network_system 1.0.0 CONFIG REQUIRED)

add_executable(vcpkg_consumer main.cpp)
target_link_libraries(vcpkg_consumer PRIVATE network_system::network_system)
