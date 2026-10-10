cmake_minimum_required(VERSION 3.25)
project(dispatch VERSION 0.1.0 LANGUAGES CXX)

include(cmake/flags.cmake)

configure_file(src/version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp @ONLY)

add_executable(dispatch src/main.cpp)
target_include_directories(dispatch PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
