cmake_minimum_required(VERSION 3.25)
project(dispatch VERSION 0.1.0 LANGUAGES CXX)

include(cmake/flags.cmake)

configure_file(src/version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp @ONLY)

add_executable(dispatch src/main.cpp src/text.cpp)
target_include_directories(dispatch PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

# На Windows проверки курса (bash) ищут файл без суффикса .exe.
if(WIN32)
  add_custom_command(
    TARGET dispatch
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:dispatch>
            $<TARGET_FILE_DIR:dispatch>/dispatch
    COMMENT "copy dispatch.exe -> dispatch for course checks")
endif()
