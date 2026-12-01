# User facing options of the S1 helpers.  They are defaults only: every
# function takes the value as an argument too, which wins.

include_guard(GLOBAL)

# Tests are for the top level project, not for projects using us as a
# subproject.
option(S1_BUILD_TESTS "Build tests added with s1_add_cxx_test." ${PROJECT_IS_TOP_LEVEL})

set(S1_SANITIZERS "" CACHE STRING
  "Sanitizers for s1 targets: any of address, undefined, leak, memory, thread.")
option(S1_SANITIZERS_FATAL
  "Stop at the first UndefinedBehaviorSanitizer report instead of going on." ON)

option(S1_ENABLE_CLANG_TIDY "Run clang-tidy when compiling s1 targets." OFF)
option(S1_CLANG_TIDY_WARNINGS_AS_ERRORS "Make clang-tidy warnings errors." OFF)
option(S1_CLANG_FORMAT_ON_BUILD
  "Reformat sources of s1 targets with clang-format before building them." OFF)

option(S1_INTERPROCEDURAL_OPTIMIZATION
  "Honor INTERPROCEDURAL_OPTIMIZATION_CONFIGS of targets (LTCG of the scripts)." ON)

option(S1_WARNINGS_AS_ERRORS
  "Honor WARNINGS_AS_ERRORS of targets (off to build with new compilers)." ON)

option(S1_MSVC_STATIC_RUNTIME "Link the static MSVC runtime (/MT)." OFF)

set(S1_CXX_STANDARD "" CACHE STRING
  "C++ standard of targets which do not give CXX_STANDARD (17, 20, ...).")

set(S1_OUTPUT_NAMING "PLATFORM" CACHE STRING
  "Library file names: PLATFORM (libtier1.a, libengine.so, engine.dll) or \
VPC (the names of the VPC scripts: tier164.a, engine64.so).")
set_property(CACHE S1_OUTPUT_NAMING PROPERTY STRINGS PLATFORM VPC)

set(S1_LIBRARY_VERSION "" CACHE STRING
  "Version of shared libraries, like 1.2.3 (libengine.so.1.2.3).  Empty: the \
project version (none if the project has none), OFF: none.")
set(S1_LIBRARY_SOVERSION "" CACHE STRING
  "ABI version of shared libraries (libengine.so.1).  Empty: the major version.")

set(S1_GTEST_SOURCE_DIR "" CACHE PATH
  "googletest sources to build tests with.  Empty: find_package(GTest).")

set(S1_PLATFORM "" CACHE STRING
  "Platform of VPC generated projects (linux64, winarm64, ...).  Empty: detect.")

option(S1_INSTALL "Generate install rules and package files." ${PROJECT_IS_TOP_LEVEL})

set(S1_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin" CACHE PATH
  "Where executables and DLLs of s1 targets are built.  One directory, so \
executables find their DLLs on Windows.")

# CMake 4.0+ (CMP0184) has the MSVC_RUNTIME_CHECKS target property, which
# s1_target_sanitizers clears.  Older versions put /RTC1 in the Debug flags,
# which the compiler rejects together with /fsanitize=address (D8016).  That
# is a directory variable, so it is removed here, for the whole tree.
string(REPLACE "," ";" s1_sanitizers "${S1_SANITIZERS}")
if(MSVC AND "address" IN_LIST s1_sanitizers AND NOT POLICY CMP0184)
  foreach(s1_flags_var CMAKE_C_FLAGS_DEBUG CMAKE_CXX_FLAGS_DEBUG)
    string(REGEX REPLACE "/RTC[1csu]+" "" ${s1_flags_var} "${${s1_flags_var}}")
  endforeach()
  unset(s1_flags_var)
endif()
unset(s1_sanitizers)

# ctest finds tests of directories below the one enabling them: S1 is
# included by the root CMakeLists.txt.
if(S1_BUILD_TESTS)
  enable_testing()
endif()
