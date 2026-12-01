# Valve Project Creator is a tool to generate build systems for Visual Studio, Xbox 360, PlayStation 3, Xcode and Make.
#
# See https://developer.valvesoftware.com/wiki/Valve_Project_Creator
#
# Supported: Windows, Linux, macOS on x86, x86-64 and ARM64.

# dimhotepus: 3.28 is in current distributions (Ubuntu 24.04) and on CI
# runners.  The range makes every policy up to 4.2 NEW: CMake 4 removed the
# old ones.  Keep it in sync with kCMakeMinimumRequired of the CMake generator
# (utils/vpc/projectgenerator_cmake.cpp).
cmake_minimum_required(VERSION 3.28...4.2)

# dimhotepus: cmake/s1 has the target helpers vpc /cmake puts into generated
# trees, vpc is built with them too.
list(APPEND CMAKE_MODULE_PATH
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake"
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/s1")

## Options that must be known before project().

# dimhotepus: Options are S1_*, the options of the s1 helpers
# (cmake/s1/S1Options.cmake) when they have one.  These are the defaults of
# vpc, set before the helpers define them.

# Use static MSVC runtime.
option(S1_MSVC_STATIC_RUNTIME "Build with static MSVC runtime." ON)

# Use portable debug database files in Release.
option(S1_PDB_IN_RELEASE "Build with PDB in Release." ON)

# Build unit tests (needs the googletest submodule in extern/googletest).
option(S1_BUILD_TESTS "Build unit tests." ON)

# Warnings are errors in CI only: downstream users with other compilers should
# not be broken by a new warning.
option(S1_WARNINGS_AS_ERRORS
  "Treat compiler (and MSVC linker) warnings as errors." OFF)

# googletest is a git submodule.
set(S1_GTEST_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/extern/googletest" CACHE PATH
  "googletest sources to build tests with.")

# Build universal (x86-64 + arm64) binaries on macOS.
option(S1_MACOS_UNIVERSAL "Build universal x86_64 + arm64 binaries on macOS." OFF)

# Must be set before project(): macOS deployment target and architectures
# are read when the compiler is detected.  arm64 needs 11.0.
if(APPLE)
  if(S1_MACOS_UNIVERSAL AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING
      "macOS architectures." FORCE)
  endif()
  if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    if(S1_MACOS_UNIVERSAL OR CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
      set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING
        "Minimum macOS version.")
    else()
      # std::filesystem and C++17 library need 10.15.
      set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING
        "Minimum macOS version.")
    endif()
  endif()
endif()

## Package information.

set(PACKAGE_NAME "vpc")

# Git is required to build software version via Git.
find_package(Git QUIET)

# dimhotepus: The version helper of the generated CMake trees, see
# cmake/s1/S1Version.cmake.
include(S1Version)

if(NOT DEFINED PACKAGE_VERSION)
  # <base>.<number of commits>, tweak 0 without Git or history (source
  # archives, zip downloads).
  s1_project_version(PACKAGE_VERSION
    BASE 1.5.2
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}"
    REV_LIST_ARGS --branches HEAD)
endif()

if(PACKAGE_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
  set(PACKAGE_VER_MAJOR "${CMAKE_MATCH_1}")
  set(PACKAGE_VER_MINOR "${CMAKE_MATCH_2}")
  set(PACKAGE_VER_PATCH "${CMAKE_MATCH_3}")
  set(PACKAGE_VER_TWEAK "${CMAKE_MATCH_4}")
else()
  message(FATAL_ERROR
    "[common]: PACKAGE_VERSION '${PACKAGE_VERSION}' must be MAJOR.MINOR.PATCH.TWEAK.")
endif()

set(PACKAGE_STRING     "${PACKAGE_NAME} ${PACKAGE_VERSION}")
set(PACKAGE_TARNAME    "${PACKAGE_NAME}-${PACKAGE_VERSION}")
set(PACKAGE_BUGREPORT  "https://github.com/Source-Authors/vpc/issues")

project(${PACKAGE_NAME}
  VERSION ${PACKAGE_VER_MAJOR}.${PACKAGE_VER_MINOR}.${PACKAGE_VER_PATCH}.${PACKAGE_VER_TWEAK}
  LANGUAGES CXX)

message(STATUS "[common]: CMake version: ${CMAKE_VERSION}.")
message(STATUS "[common]: ${PACKAGE_NAME} version: ${PACKAGE_VERSION}.")

# Default to Release for single-config generators only.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
endif()

# Export compile commands for tools like clang-tidy.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL
  "CMake should export compile commmands as tools use it.")

## Common variables.

# Setup root directory of the vpc project.
set(S1_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(S1_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")

set(S1_OS_MACOS OFF)
set(S1_OS_LINUX OFF)
set(S1_OS_WIN OFF)
set(S1_OS_POSIX OFF)

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  set(S1_OS_MACOS ON)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(S1_OS_LINUX ON)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  set(S1_OS_WIN ON)
else()
  message(FATAL_ERROR "[common]: Unsupported system ${CMAKE_SYSTEM_NAME}.")
endif()

if(S1_OS_MACOS OR S1_OS_LINUX)
  set(S1_OS_POSIX ON)
endif()

message(STATUS
  "[common]: ${PACKAGE_NAME} using CMake generator: ${CMAKE_GENERATOR}.")
message(STATUS "[common]: ${PACKAGE_NAME} cxx compiler: ${CMAKE_CXX_COMPILER}.")
message(STATUS
  "[common]: ${PACKAGE_NAME} target: ${CMAKE_SYSTEM_NAME} "
  "${CMAKE_SYSTEM_PROCESSOR}, ${CMAKE_SIZEOF_VOID_P} byte pointers.")
if(CMAKE_BUILD_TYPE)
  message(STATUS "[common]: ${PACKAGE_NAME} build type: ${CMAKE_BUILD_TYPE}.")
endif()
if(XCODE_VERSION)
  message(STATUS "[common]: ${PACKAGE_NAME} using XCode version: ${XCODE_VERSION}.")
endif()

if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse --abbrev-ref HEAD
    WORKING_DIRECTORY "${S1_ROOT_DIR}"
    OUTPUT_VARIABLE S1_GIT_BRANCH
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
    WORKING_DIRECTORY "${S1_ROOT_DIR}"
    OUTPUT_VARIABLE S1_GIT_COMMIT_HASH
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" log -1 --format=%s
    WORKING_DIRECTORY "${S1_ROOT_DIR}"
    OUTPUT_VARIABLE S1_GIT_COMMIT_SUBJECT
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  message(STATUS
    "[common]: Git using branch '${S1_GIT_BRANCH}', "
    "commit ${S1_GIT_COMMIT_HASH} | ${S1_GIT_COMMIT_SUBJECT}.")
endif()

# Select correct threading library.
if(NOT S1_OS_WIN)
  set(CMAKE_THREAD_PREFER_PTHREAD ON)
  set(THREADS_PREFER_PTHREAD_FLAG ON)
endif()
find_package(Threads REQUIRED)

# dimhotepus: Sanitizers, the MSVC runtime and the C++ standard are target
# settings, given to the s1 helpers as arguments (S1CxxTargets.cmake).
include(S1)
include(VpcCompilerOptions)
include(VpcSources)

# Settings of every vpc target.  Sanitizers (S1_SANITIZERS) and the MSVC
# runtime (S1_MSVC_STATIC_RUNTIME) come from the s1 options.
set(vpc_target_args
  CXX_STANDARD 17
  CXX_EXTENSIONS OFF)

if(S1_OS_WIN)
  set(SE_PRODUCT_NAME "Valve Project Creator")

  # Generate common product version info.
  configure_file(
    ${S1_ROOT_DIR}/build/product_version_config.h.cmake.in
    ${S1_BINARY_DIR}/build/product_version_config.h
  )

  # Generate app version info.
  configure_file(
    ${S1_ROOT_DIR}/build/app_version_config.h.cmake.in
    ${S1_BINARY_DIR}/build/app_version_config.h
  )

  # Generate visual styles manifest info.
  configure_file(
    ${S1_ROOT_DIR}/build/win/manifests/enable-visual-styles.manifest.cmake.in
    ${S1_BINARY_DIR}/manifests/enable-visual-styles.manifest
  )
endif()

## The vpc core library.

# One OBJECT library, not a static one.  A static library lets the
# linker drop objects nobody references, and tier0 relies on static
# constructors in them (CClockSpeedInit in fasttimer.cpp sets the clock speed
# every timer divides by).  Object files are always linked.
set(vpc_core_sources ${S1_VPC_CORE_SOURCES} ${S1_VPC_CORE_HEADERS})
set(vpc_core_definitions "")
set(vpc_core_libraries vpc_compile_options Threads::Threads ${CMAKE_DL_LIBS})

if(S1_OS_WIN)
  list(APPEND vpc_core_sources ${S1_VPC_WIN_SOURCES} ${S1_VPC_WIN_HEADERS})
  list(APPEND vpc_core_definitions STRICT=1 NOMINMAX=1 _CRT_SECURE_NO_WARNINGS=1)
endif()

if(S1_OS_POSIX)
  list(APPEND vpc_core_sources ${S1_VPC_POSIX_SOURCES})

  # dimhotepus: vstdlib/vstrtools.cpp uses iconv on POSIX.  It is a part of
  # glibc on Linux, but a separate libiconv on macOS: linking failed there with
  # "Undefined symbols: _iconv, _iconv_open, _iconv_close".  FindIconv handles
  # both (Iconv::Iconv links nothing when iconv is built into the C library).
  find_package(Iconv REQUIRED)
  list(APPEND vpc_core_libraries Iconv::Iconv)
endif()

# dimhotepus: The CMake helpers `vpc /cmake` writes into generated trees.
include(VpcEmbedFiles)
vpc_embed_files(DIRECTORY "${S1_ROOT_DIR}/cmake/s1"
  OUTPUT "${S1_BINARY_DIR}/generated/cmake_embedded_files.cpp")
list(APPEND vpc_core_sources
  "${S1_BINARY_DIR}/generated/cmake_embedded_files.cpp")

s1_add_cxx_object_library(vpc_core
  SOURCES ${vpc_core_sources}
  PUBLIC_INCLUDE_DIRECTORIES
    "${S1_ROOT_DIR}"
    "${S1_ROOT_DIR}/public"
    "${S1_BINARY_DIR}/build"
  PRIVATE_INCLUDE_DIRECTORIES "${S1_ROOT_DIR}/utils/vpc"
  PUBLIC_DEFINITIONS ${vpc_core_definitions}
  PUBLIC_LINK_LIBRARIES ${vpc_core_libraries}
  # Linked into executables only.
  POSITION_INDEPENDENT_CODE OFF
  NO_INSTALL
  FOLDER vpc
  ${vpc_target_args})

## The vpc executable.

set(vpc_sources ${S1_VPC_MAIN_SOURCE})
set(vpc_definitions "")

if(S1_OS_WIN)
  list(APPEND vpc_sources
    resource.h
    "${S1_BINARY_DIR}/manifests/enable-visual-styles.manifest"
    build/win/manifests/dpi-aware.manifest
    build/win/manifests/heap-type.manifest
    build/win/manifests/supported-os.manifest
    build/win/manifests/ultra-high-scroll-resolution.manifest
    build/win/manifests/utf-8-code-page.manifest
    build/win/resource_scripts/windows_app_base.rc)
  list(APPEND vpc_definitions
    SE_PRODUCT_INTERNAL_NAME_STRING="${PACKAGE_NAME}"
    SE_PRODUCT_ORIGINAL_NAME_STRING="${PACKAGE_NAME}.exe")
endif()

# s1::vpc in the build tree and in the package (find_package(vpc)).
s1_add_cxx_executable(${PACKAGE_NAME}
  SOURCES ${vpc_sources}
  PRIVATE_DEFINITIONS ${vpc_definitions}
  PRIVATE_LINK_LIBRARIES vpc_core
  FOLDER vpc
  ${vpc_target_args})

## Tests

if(S1_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)

  # dimhotepus: /guard:ehcont is available for x64 only, other targets
  # (x86, ARM64) reject or ignore it with a warning.
  if(MSVC AND
     (CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64" OR
     (NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID AND CMAKE_SIZEOF_VOID_P EQUAL 8
      AND CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x64|x86_64")))
    # gtest has EH or complex EH metadata.
    target_compile_options(gtest
      PRIVATE
        # Enable Control Flow Guard EH metadata.
        /guard:ehcont
    )
  endif()
endif()

## Code quality

# clang-format targets (format, format-check) for the sources of vpc targets,
# clang-tidy with -DS1_ENABLE_CLANG_TIDY=ON.  See S1CodeQuality.cmake.
s1_add_clang_format_targets()

## Install

# Install only when we are the top level project: a parent should decide what
# to ship.
if(PROJECT_IS_TOP_LEVEL)
  # Bundle Windows Universal CRT, too.
  include(InstallRequiredSystemLibraries)

  include(GNUInstallDirs)

  # vpc, its PDB, and the package files: find_package(vpc) gives s1::vpc.
  s1_install_package(NAME ${PACKAGE_NAME} NAMESPACE s1:: INSTALL ON)

  # These files are not in source archives / zips and a missing file failed
  # the whole install step.  Documents should not be executable.
  foreach(doc LICENSE README.md SECURITY.md)
    if(EXISTS "${S1_ROOT_DIR}/${doc}")
      install(FILES "${S1_ROOT_DIR}/${doc}" DESTINATION .)
    endif()
  endforeach()
endif()
