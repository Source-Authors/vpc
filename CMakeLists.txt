# Valve Project Creator is a tool to generate build systems for Visual Studio, Xbox 360, PlayStation 3, Xcode and Make.
#
# See https://developer.valvesoftware.com/wiki/Valve_Project_Creator
#
# Supported: Windows, Linux, macOS on x86, x86-64 and ARM64.

# 3.16+ We need CMP0091 (CMAKE_MSVC_RUNTIME_LIBRARY, the
# supported way to pick the static MSVC runtime instead of rewriting /MD flags),
# object libraries that can link to other targets, and target_link_options.
cmake_minimum_required(VERSION 3.16)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

## Options that must be known before project().

# Use static MSVC runtime.
option(SE_VPC_ENABLE_STATIC_MSVC_RUNTIME "Build with static MSVC runtime." ON)

# Use portable debug database files in Release.
option(SE_VPC_ENABLE_PDB_IN_RELEASE "Build with PDB in Release." ON)

# Build unit tests (needs the googletest submodule in extern/googletest).
option(SE_VPC_BUILD_TESTS "Build unit tests." ON)

# Build universal (x86-64 + arm64) binaries on macOS.
option(SE_VPC_MACOS_UNIVERSAL "Build universal x86_64 + arm64 binaries on macOS." OFF)

# CMAKE_MSVC_RUNTIME_LIBRARY (CMP0091) is global, so googletest gets the same
# runtime and links without LNK2038 mismatches.
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
  if(SE_VPC_ENABLE_STATIC_MSVC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  else()
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
  endif()
endif()

# Must be set before project(): macOS deployment target and architectures
# are read when the compiler is detected.  arm64 needs 11.0.
if(APPLE)
  if(SE_VPC_MACOS_UNIVERSAL AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING
      "macOS architectures." FORCE)
  endif()
  if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    if(SE_VPC_MACOS_UNIVERSAL OR CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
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

if(NOT DEFINED PACKAGE_VERSION)
  set(PACKAGE_VER_MAJOR 1)
  set(PACKAGE_VER_MINOR 5)
  set(PACKAGE_VER_PATCH 2)
  set(PACKAGE_VER_TWEAK 0)

  # Supports when Git or a .git directory was missing
  # (source archives, zip downloads), and used the invalid message mode FATAL
  # which did not stop configuration.
  if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" rev-list --count --branches HEAD
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      OUTPUT_VARIABLE SE_VPC_GIT_VERSION
      RESULT_VARIABLE SE_VPC_GIT_VERSION_RESULT
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET)

    if(SE_VPC_GIT_VERSION_RESULT EQUAL 0 AND SE_VPC_GIT_VERSION MATCHES "^[0-9]+$")
      set(PACKAGE_VER_TWEAK "${SE_VPC_GIT_VERSION}")
    else()
      message(WARNING
        "[common]: Unable to extract Git software version, using tweak 0.")
    endif()
  else()
    message(STATUS "[common]: No Git history, using tweak 0 for the version.")
  endif()

  set(PACKAGE_VERSION
    "${PACKAGE_VER_MAJOR}.${PACKAGE_VER_MINOR}.${PACKAGE_VER_PATCH}.${PACKAGE_VER_TWEAK}")
elseif(PACKAGE_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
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

# C++ standard can be overridden when this is used as a sub-project.
if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
endif()

## Common variables.

# Setup root directory of the vpc project.
set(SE_VPC_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(SE_VPC_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")

set(SE_VPC_OS_MACOS OFF)
set(SE_VPC_OS_LINUX OFF)
set(SE_VPC_OS_WIN OFF)
set(SE_VPC_OS_POSIX OFF)

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  set(SE_VPC_OS_MACOS ON)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(SE_VPC_OS_LINUX ON)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  set(SE_VPC_OS_WIN ON)
else()
  message(FATAL_ERROR "[common]: Unsupported system ${CMAKE_SYSTEM_NAME}.")
endif()

if(SE_VPC_OS_MACOS OR SE_VPC_OS_LINUX)
  set(SE_VPC_OS_POSIX ON)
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
    WORKING_DIRECTORY "${SE_VPC_ROOT_DIR}"
    OUTPUT_VARIABLE SE_VPC_GIT_BRANCH
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
    WORKING_DIRECTORY "${SE_VPC_ROOT_DIR}"
    OUTPUT_VARIABLE SE_VPC_GIT_COMMIT_HASH
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" log -1 --format=%s
    WORKING_DIRECTORY "${SE_VPC_ROOT_DIR}"
    OUTPUT_VARIABLE SE_VPC_GIT_COMMIT_SUBJECT
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  message(STATUS
    "[common]: Git using branch '${SE_VPC_GIT_BRANCH}', "
    "commit ${SE_VPC_GIT_COMMIT_HASH} | ${SE_VPC_GIT_COMMIT_SUBJECT}.")
endif()

# Select correct threading library.
if(NOT SE_VPC_OS_WIN)
  set(CMAKE_THREAD_PREFER_PTHREAD ON)
  set(THREADS_PREFER_PTHREAD_FLAG ON)
endif()
find_package(Threads REQUIRED)

# Sanitizers must be configured before any target is created: the flags are
# directory wide so dependencies (googletest) are instrumented too.
include(SeVpcSanitizers)
include(SeVpcCompilerOptions)
include(SeVpcSources)

if(SE_VPC_OS_WIN)
  set(SE_PRODUCT_NAME "Valve Project Creator")

  # Generate common product version info.
  configure_file(
    ${SE_VPC_ROOT_DIR}/build/product_version_config.h.cmake.in
    ${SE_VPC_BINARY_DIR}/build/product_version_config.h
  )

  # Generate app version info.
  configure_file(
    ${SE_VPC_ROOT_DIR}/build/app_version_config.h.cmake.in
    ${SE_VPC_BINARY_DIR}/build/app_version_config.h
  )

  # Generate visual styles manifest info.
  configure_file(
    ${SE_VPC_ROOT_DIR}/build/win/manifests/enable-visual-styles.manifest.cmake.in
    ${SE_VPC_BINARY_DIR}/manifests/enable-visual-styles.manifest
  )
endif()

## The vpc core library.

# One OBJECT library, not a static one.  A static library lets the
# linker drop objects nobody references, and tier0 relies on static
# constructors in them (CClockSpeedInit in fasttimer.cpp sets the clock speed
# every timer divides by).  Object files are always linked.
add_library(vpc_core OBJECT ${SE_VPC_CORE_SOURCES} ${SE_VPC_CORE_HEADERS})

target_include_directories(vpc_core
  PUBLIC
    ${SE_VPC_ROOT_DIR}
    ${SE_VPC_ROOT_DIR}/public
    ${SE_VPC_BINARY_DIR}/build
)

target_link_libraries(vpc_core
  PUBLIC
    vpc_compile_options
    Threads::Threads
    ${CMAKE_DL_LIBS}
)

if(SE_VPC_OS_WIN)
  target_sources(vpc_core
    PRIVATE
      ${SE_VPC_WIN_SOURCES}
      ${SE_VPC_WIN_HEADERS}
  )

  target_compile_definitions(vpc_core
    PUBLIC
      STRICT=1
      NOMINMAX=1
      _CRT_SECURE_NO_WARNINGS=1
  )
endif()

if(SE_VPC_OS_POSIX)
  target_sources(vpc_core PRIVATE ${SE_VPC_POSIX_SOURCES})

  # dimhotepus: vstdlib/vstrtools.cpp uses iconv on POSIX.  It is a part of
  # glibc on Linux, but a separate libiconv on macOS: linking failed there with
  # "Undefined symbols: _iconv, _iconv_open, _iconv_close".  FindIconv handles
  # both (Iconv::Iconv links nothing when iconv is built into the C library).
  find_package(Iconv REQUIRED)
  target_link_libraries(vpc_core PUBLIC Iconv::Iconv)
endif()

## The vpc executable.

add_executable(${PACKAGE_NAME} ${SE_VPC_MAIN_SOURCE})

target_link_libraries(${PACKAGE_NAME} PRIVATE vpc_core)

# dimhotepus: MSVC ASan runtime DLL must be next to the executable.
se_vpc_copy_sanitizer_runtime(${PACKAGE_NAME})

if(SE_VPC_OS_WIN)
  target_sources(${PACKAGE_NAME}
    PRIVATE
      resource.h
      ${SE_VPC_BINARY_DIR}/manifests/enable-visual-styles.manifest
      build/win/manifests/dpi-aware.manifest
      build/win/manifests/heap-type.manifest
      build/win/manifests/supported-os.manifest
      build/win/manifests/ultra-high-scroll-resolution.manifest
      build/win/manifests/utf-8-code-page.manifest
      build/win/resource_scripts/windows_app_base.rc
  )

  target_compile_definitions(${PACKAGE_NAME}
    PRIVATE
      SE_PRODUCT_INTERNAL_NAME_STRING="${PACKAGE_NAME}"
      SE_PRODUCT_ORIGINAL_NAME_STRING="${PACKAGE_NAME}.exe"
  )
endif()

## Tests

if(SE_VPC_BUILD_TESTS)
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

## Install

# Install only when we are the top level project: a parent should decide what
# to ship.
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  # Bundle Windows Universal CRT, too.
  include(InstallRequiredSystemLibraries)

  include(GNUInstallDirs)

  # The defaults (rwxr-xr-x) are what executables need.
  install(
    TARGETS ${PACKAGE_NAME}
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
  )

  # TARGET_PDB_FILE is empty for non MSVC compilers and an empty path breaks
  # install(FILES).
  if(MSVC)
    install(
      FILES $<TARGET_PDB_FILE:${PACKAGE_NAME}>
      DESTINATION "${CMAKE_INSTALL_BINDIR}"
      OPTIONAL
    )
  endif()

  # These files are not in source archives / zips and a missing file failed
  # the whole install step.  Documents should not be executable.
  foreach(doc LICENSE README.md SECURITY.md)
    if(EXISTS "${SE_VPC_ROOT_DIR}/${doc}")
      install(FILES "${SE_VPC_ROOT_DIR}/${doc}" DESTINATION .)
    endif()
  endforeach()
endif()
