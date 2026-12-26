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
  src/core/sla.cpp
  src/core/stats.cpp)
target_include_directories(dispatch_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(dispatch src/cli/main.cpp)
target_link_libraries(dispatch PRIVATE dispatch_core)
target_include_directories(dispatch PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

enable_testing()
add_executable(dispatch_tests tests/test_core.cpp)
target_link_libraries(dispatch_tests PRIVATE dispatch_core)
target_include_directories(dispatch_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/checks)
add_test(NAME dispatch_tests COMMAND dispatch_tests)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

add_library(dispatch_gui_lib STATIC
  src/gui/main_window.cpp
  src/gui/request_model.cpp
  src/gui/day_chart.cpp
  src/gui/new_request_dialog.cpp
  src/gui/new_request_dialog.ui)
target_include_directories(dispatch_gui_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/gui)
target_link_libraries(dispatch_gui_lib PUBLIC dispatch_core Qt6::Widgets)

# MinGW moc не создаёт выходные файлы в пути с кириллицей.
if(MINGW AND CMAKE_CURRENT_BINARY_DIR MATCHES "[^ -~]")
  file(TO_CMAKE_PATH "$ENV{TEMP}" autogen_temp)
  string(SHA256 autogen_id "${CMAKE_CURRENT_BINARY_DIR}")
  set_target_properties(dispatch_gui_lib PROPERTIES
    AUTOGEN_BUILD_DIR "${autogen_temp}/dispatch-autogen/${autogen_id}")
endif()

add_executable(dispatch-gui src/gui/main.cpp)
target_link_libraries(dispatch-gui PRIVATE dispatch_gui_lib)

# На Windows проверки курса (bash) ищут файл без суффикса .exe.
if(WIN32)
  add_custom_command(
    TARGET dispatch-gui
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:dispatch-gui>
            $<TARGET_FILE_DIR:dispatch-gui>/dispatch-gui
    COMMENT "copy dispatch-gui.exe -> dispatch-gui for course checks")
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
