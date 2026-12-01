# dimhotepus: End to end test of the CMake generator.
#
# Generates tests/data/cmake_example with `vpc /cmake`, then configures,
# builds and tests the generated tree with the compiler of this build, installs
# it and builds a consumer of its package from the build and the install tree.
#
#   cmake -DVPC_EXE=<vpc> -DEXAMPLE_DIR=<tests/data/cmake_example>
#         -DWORK_DIR=<dir> -DCONFIG=<Debug|Release> -DGENERATOR=<generator>
#         [-DGENERATOR_PLATFORM=<x64>] [-DCXX_COMPILER=<c++>]
#         [-DC_COMPILER=<cc>] [-DCXX_FLAGS=<flags>] [-DOSX_ARCHITECTURES=<arch>]
#         [-DSANITIZERS=<list>] [-DMSVC_STATIC_RUNTIME=ON|OFF]
#         [-DGTEST_SOURCE_DIR=<dir>] -P cmake_example_test.cmake

cmake_minimum_required(VERSION 3.28...4.2)

foreach(var VPC_EXE EXAMPLE_DIR WORK_DIR CONFIG GENERATOR)
  if(NOT ${var})
    message(FATAL_ERROR "cmake_example_test: ${var} is required.")
  endif()
endforeach()

# Runs a command, fails the test with its output when it fails.
function(run_step name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "WORKING_DIRECTORY" "COMMAND")
  message(STATUS "==== ${name}")
  execute_process(
    COMMAND ${arg_COMMAND}
    WORKING_DIRECTORY "${arg_WORKING_DIRECTORY}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "${name} failed (${result}):\n${output}")
  endif()
  # Enough to see what happened, the full output when it fails.
  string(LENGTH "${output}" length)
  if(length GREATER 4000)
    math(EXPR start "${length} - 4000")
    string(SUBSTRING "${output}" ${start} -1 output)
  endif()
  message(STATUS "${output}")
endfunction()

set(source_dir "${WORK_DIR}/src")
set(build_dir "${WORK_DIR}/build")
set(install_dir "${WORK_DIR}/install")

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${EXAMPLE_DIR}/" DESTINATION "${source_dir}")

# vpc on Windows runs from <source root>/devtools/bin only (it restarts itself
# from there).  Copy it with its DLLs (the MSVC ASan runtime).
cmake_path(GET VPC_EXE FILENAME vpc_name)
cmake_path(GET VPC_EXE PARENT_PATH vpc_dir)
file(COPY "${VPC_EXE}" DESTINATION "${source_dir}/devtools/bin")
file(GLOB vpc_dlls "${vpc_dir}/*.dll")
if(vpc_dlls)
  file(COPY ${vpc_dlls} DESTINATION "${source_dir}/devtools/bin")
endif()

# A repository with two commits: the project version is 1.2.3.2, the number
# of commits is the tweak (S1Version.cmake).  Without Git the tweak is 0.
find_package(Git QUIET)
set(tweak 0)
if(GIT_FOUND)
  set(git "${GIT_EXECUTABLE}" -c user.name=vpc -c user.email=vpc@localhost
    -c core.autocrlf=false -c commit.gpgsign=false)
  run_step("git init" COMMAND ${git} init -q WORKING_DIRECTORY "${source_dir}")
  run_step("git add" COMMAND ${git} add -A WORKING_DIRECTORY "${source_dir}")
  run_step("git commit"
    COMMAND ${git} commit -q -m "Example" WORKING_DIRECTORY "${source_dir}")
  run_step("git commit"
    COMMAND ${git} commit -q --allow-empty -m "Second"
    WORKING_DIRECTORY "${source_dir}")
  set(tweak 2)
endif()
set(version "1.2.3.${tweak}")

run_step("vpc /cmake"
  COMMAND "${source_dir}/devtools/bin/${vpc_name}" /cmake /cmakeversion:1.2.3 /example /define:LTCG +everything
  WORKING_DIRECTORY "${source_dir}")

foreach(file CMakeLists.txt CMakePresets.json cmake/s1/S1.cmake
             cmake/vpc/platforms.cmake mathlib/CMakeLists.txt
             mathlib/mathlib_linux64.cmake mathlib/mathlib_winarm64.cmake
             mathlib/mathlib_osxarm64.cmake)
  if(NOT EXISTS "${source_dir}/${file}")
    message(FATAL_ERROR "vpc /cmake did not generate ${file}.")
  endif()
endforeach()

# Same toolchain as this build.
set(toolchain_args -G "${GENERATOR}")
if(GENERATOR_PLATFORM)
  list(APPEND toolchain_args -A "${GENERATOR_PLATFORM}")
endif()
if(CXX_COMPILER)
  list(APPEND toolchain_args "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}")
endif()
if(C_COMPILER)
  list(APPEND toolchain_args "-DCMAKE_C_COMPILER=${C_COMPILER}")
endif()
if(CXX_FLAGS)
  list(APPEND toolchain_args "-DCMAKE_C_FLAGS=${CXX_FLAGS}" "-DCMAKE_CXX_FLAGS=${CXX_FLAGS}")
endif()
if(OSX_ARCHITECTURES)
  list(APPEND toolchain_args "-DCMAKE_OSX_ARCHITECTURES=${OSX_ARCHITECTURES}")
endif()
if(NOT GENERATOR MATCHES "Visual Studio|Xcode|Multi-Config")
  list(APPEND toolchain_args "-DCMAKE_BUILD_TYPE=${CONFIG}")
endif()

# Platform library names (the default), versioned by the project version:
# libgreeter.so.1.2.3.<commits>.
set(example_args "-DS1_SANITIZERS=${SANITIZERS}")
if(DEFINED MSVC_STATIC_RUNTIME)
  list(APPEND example_args "-DS1_MSVC_STATIC_RUNTIME=${MSVC_STATIC_RUNTIME}")
endif()
if(GTEST_SOURCE_DIR)
  list(APPEND example_args "-DS1_GTEST_SOURCE_DIR=${GTEST_SOURCE_DIR}")
endif()

run_step("Configure generated tree"
  COMMAND "${CMAKE_COMMAND}" -S "${source_dir}" -B "${build_dir}"
    ${toolchain_args} ${example_args} -DS1_BUILD_TESTS=ON
  WORKING_DIRECTORY "${WORK_DIR}")
run_step("Build generated tree"
  COMMAND "${CMAKE_COMMAND}" --build "${build_dir}" --config "${CONFIG}" --parallel
  WORKING_DIRECTORY "${WORK_DIR}")
run_step("Test generated tree"
  COMMAND "${CMAKE_CTEST_COMMAND}" -C "${CONFIG}" --output-on-failure
    --no-tests=error
  WORKING_DIRECTORY "${build_dir}")
run_step("Install generated tree"
  COMMAND "${CMAKE_COMMAND}" --install "${build_dir}" --config "${CONFIG}"
    --prefix "${install_dir}"
  WORKING_DIRECTORY "${WORK_DIR}")

# Installs mirror where the scripts put outputs, relative to the parent of
# the tree: $SRCDIR\..\game\bin is game/bin, $SRCDIR\lib\public is
# src/lib/public.  Library names of the platform, versioned shared libraries.
if(WIN32)
  set(expected game/bin/app.exe game/bin/greeter.dll src/lib/public/greeter.lib
               src/lib/public/mathlib.lib)
elseif(APPLE)
  set(expected game/bin/app game/bin/libgreeter.${version}.dylib
               game/bin/libgreeter.1.dylib game/bin/libgreeter.dylib
               src/lib/public/libmathlib.a)
else()
  set(expected game/bin/app game/bin/libgreeter.so.${version}
               game/bin/libgreeter.so.1 game/bin/libgreeter.so
               src/lib/public/libmathlib.a)
endif()
list(APPEND expected lib/cmake/Example/ExampleConfigVersion.cmake)
file(READ "${install_dir}/lib/cmake/Example/ExampleConfigVersion.cmake" config_version)
if(NOT config_version MATCHES "PACKAGE_VERSION \"${version}\"")
  message(FATAL_ERROR "The package version is not ${version}:\n${config_version}")
endif()
foreach(file IN LISTS expected)
  if(NOT EXISTS "${install_dir}/${file}")
    file(GLOB_RECURSE installed RELATIVE "${install_dir}" "${install_dir}/*")
    message(FATAL_ERROR "${file} is not installed.  Installed: ${installed}")
  endif()
endforeach()

# The installed executable runs: it finds its shared library (RPATH, or the
# DLL next to it).
if(WIN32)
  set(app "${install_dir}/game/bin/app.exe")
else()
  set(app "${install_dir}/game/bin/app")
endif()
if(NOT SANITIZERS)
  run_step("Run installed app" COMMAND "${app}" WORKING_DIRECTORY "${WORK_DIR}")
endif()

# Groups: without S1_BUILD_GAME and S1_BUILD_EVERYTHING nothing is built.
execute_process(
  COMMAND "${CMAKE_COMMAND}" -S "${source_dir}" -B "${WORK_DIR}/no-groups"
    ${toolchain_args} -DS1_BUILD_GAME=OFF -DS1_BUILD_EVERYTHING=OFF
    -DS1_BUILD_TESTS=OFF
  RESULT_VARIABLE result
  OUTPUT_VARIABLE output
  ERROR_VARIABLE output)
if(NOT result EQUAL 0 OR NOT output MATCHES "\\[s1\\]: 0 projects of groups: \\.")
  message(FATAL_ERROR "Configuring without groups failed (${result}):\n${output}")
endif()

# The consumer links the static library: same MSVC runtime (LNK2038).
set(consumer_args "")
if(MSVC_STATIC_RUNTIME)
  list(APPEND consumer_args
    "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# The package from the build tree and from the install tree.
foreach(kind build install)
  if(kind STREQUAL "build")
    set(package_args "-DExample_DIR=${build_dir}/s1/package/Example")
  else()
    set(package_args "-DCMAKE_PREFIX_PATH=${install_dir}")
  endif()
  set(consumer_dir "${WORK_DIR}/consumer-${kind}")

  run_step("Configure consumer of the ${kind} tree"
    COMMAND "${CMAKE_COMMAND}" -S "${source_dir}/consumer" -B "${consumer_dir}"
      ${toolchain_args} ${package_args} ${consumer_args}
      "-DEXAMPLE_INCLUDE_DIR=${source_dir}/public"
    WORKING_DIRECTORY "${WORK_DIR}")
  run_step("Build consumer of the ${kind} tree"
    COMMAND "${CMAKE_COMMAND}" --build "${consumer_dir}" --config "${CONFIG}"
    WORKING_DIRECTORY "${WORK_DIR}")
  # The consumer is not instrumented: with sanitizers the instrumented
  # libraries need runtimes it does not have (MSVC ASan DLL).  Built only.
  if(NOT SANITIZERS)
    run_step("Test consumer of the ${kind} tree"
      COMMAND "${CMAKE_CTEST_COMMAND}" -C "${CONFIG}" --output-on-failure
        --no-tests=error
      WORKING_DIRECTORY "${consumer_dir}")
  endif()
endforeach()

# A second run changes nothing.
execute_process(
  COMMAND "${source_dir}/devtools/bin/${vpc_name}" /cmake /cmakeversion:1.2.3 /example /define:LTCG +everything
  WORKING_DIRECTORY "${source_dir}"
  RESULT_VARIABLE result
  OUTPUT_VARIABLE output
  ERROR_VARIABLE output)
if(NOT result EQUAL 0 OR NOT output MATCHES "CMake: 0 files written")
  message(FATAL_ERROR "Second vpc /cmake run changed files (${result}):\n${output}")
endif()

message(STATUS "Generated CMake tree builds, tests, installs and exports.")
