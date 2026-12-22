cmake_minimum_required(VERSION 3.25)
project(dispatch VERSION 0.1.0 LANGUAGES CXX)

include(cmake/flags.cmake)

configure_file(src/version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp @ONLY)

add_library(dispatch_core STATIC
  src/core/request.cpp
  src/core/store.cpp
  src/core/text.cpp
  src/core/registry.cpp
  src/core/masters.cpp
  src/core/queue.cpp
  src/core/sla.cpp)
target_include_directories(dispatch_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(dispatch src/cli/main.cpp)
target_link_libraries(dispatch PRIVATE dispatch_core)
target_include_directories(dispatch PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

enable_testing()
add_executable(dispatch_tests tests/test_core.cpp)
target_link_libraries(dispatch_tests PRIVATE dispatch_core)
target_include_directories(dispatch_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/checks)
add_test(NAME dispatch_tests COMMAND dispatch_tests)

# На Windows проверки курса (bash) ищут файл без суффикса .exe.
if(WIN32)
  add_custom_command(
    TARGET dispatch
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:dispatch>
            $<TARGET_FILE_DIR:dispatch>/dispatch
    COMMENT "copy dispatch.exe -> dispatch for course checks")
  add_custom_command(
    TARGET dispatch_tests
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:dispatch_tests>
            $<TARGET_FILE_DIR:dispatch_tests>/dispatch_tests
    COMMENT "copy dispatch_tests.exe -> dispatch_tests for course checks")
endif()
