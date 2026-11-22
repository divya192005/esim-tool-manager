cmake_minimum_required(VERSION 3.10)
project(esim_tool_manager VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Library with all the logic (shared by the program and the tests).
add_library(etm_core STATIC
  src/models.cpp src/version_utils.cpp src/process_utils.cpp src/env_detect.cpp
  src/config.cpp src/logger.cpp src/tool_checker.cpp src/installer.cpp
  src/dependency_checker.cpp src/cli.cpp)
target_include_directories(etm_core PUBLIC include)
if(NOT MSVC)
  target_compile_options(etm_core PRIVATE -Wall -Wextra)
endif()

add_executable(toolmanager src/main.cpp)
target_link_libraries(toolmanager PRIVATE etm_core)

enable_testing()
add_executable(run_tests tests/test_main.cpp)
target_link_libraries(run_tests PRIVATE etm_core)
add_test(NAME unit_tests COMMAND run_tests)
