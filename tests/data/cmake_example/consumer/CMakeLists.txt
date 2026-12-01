# Uses the package of the example (its build tree or its install tree):
#
#   cmake -S consumer -B <dir> -DExample_DIR=<example build>/s1/package/Example
#   cmake -S consumer -B <dir> -DCMAKE_PREFIX_PATH=<example install prefix>
#
# EXAMPLE_INCLUDE_DIR is the public directory of the example: VPC scripts do
# not say which headers are public, so packages have none.

cmake_minimum_required(VERSION 3.28...4.2)

project(consumer LANGUAGES CXX)

find_package(Example CONFIG REQUIRED)

add_executable(consumer consumer.cpp)
target_include_directories(consumer PRIVATE "${EXAMPLE_INCLUDE_DIR}")
target_link_libraries(consumer PRIVATE s1::greeter s1::mathlib)

# DLLs next to the executable on Windows.
if(WIN32)
  add_custom_command(TARGET consumer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      $<TARGET_RUNTIME_DLLS:consumer> $<TARGET_FILE_DIR:consumer>
    COMMAND_EXPAND_LISTS)
endif()

enable_testing()
add_test(NAME consumer_runs COMMAND consumer)
