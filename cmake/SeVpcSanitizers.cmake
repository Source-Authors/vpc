# Sanitizer support for vpc.
#
# Select sanitizers with -DSE_VPC_SANITIZE=<list>, where the list is separated by
# `;` or `,` and has any of: address, undefined, thread, leak.  Examples:
#
#   -DSE_VPC_SANITIZE=address;undefined   (ASan + UBSan, the default CI job)
#   -DSE_VPC_SANITIZE=thread              (TSan)
#   -DSE_VPC_SANITIZE=leak                (stand alone LeakSanitizer)
#
# The flags are applied to the whole directory tree (so googletest is built with
# them as well): mixing instrumented and plain code gives false positives for
# thread and memory sanitizers.

# Sanitizers find different bugs and ASan can not be combined with TSan, so a
# single switch could never cover them.
set(SE_VPC_SANITIZE "" CACHE STRING
  "Sanitizers to enable: any of address, undefined, thread, leak.")
option(SE_VPC_SANITIZE_FATAL
  "Abort on the first undefined behavior report instead of continuing." ON)

set(SE_VPC_SANITIZERS "${SE_VPC_SANITIZE}")
string(REPLACE "," ";" SE_VPC_SANITIZERS "${SE_VPC_SANITIZERS}")
list(REMOVE_DUPLICATES SE_VPC_SANITIZERS)

set(SE_VPC_SANITIZER_COMPILE_FLAGS "")
set(SE_VPC_SANITIZER_LINK_FLAGS "")

if(SE_VPC_SANITIZERS)
  foreach(san IN LISTS SE_VPC_SANITIZERS)
    if(NOT san MATCHES "^(address|undefined|thread|leak)$")
      message(FATAL_ERROR
        "[sanitizers]: Unknown sanitizer '${san}'. "
        "Use any of: address, undefined, thread, leak.")
    endif()
  endforeach()

  # Fail at configure time with a clear message: the compiler error for
  # incompatible sanitizer combinations is cryptic.
  if("thread" IN_LIST SE_VPC_SANITIZERS AND
     ("address" IN_LIST SE_VPC_SANITIZERS OR "leak" IN_LIST SE_VPC_SANITIZERS))
    message(FATAL_ERROR
      "[sanitizers]: 'thread' can not be combined with 'address' or 'leak'.")
  endif()

  if(MSVC)
    # MSVC implements only AddressSanitizer for now.
    if(NOT SE_VPC_SANITIZERS STREQUAL "address")
      message(FATAL_ERROR
        "[sanitizers]: MSVC supports only SE_VPC_SANITIZE=address.")
    endif()

    # /Zi is required, and incremental linking / edit and continue
    # are not compatible with ASan.
    list(APPEND SE_VPC_SANITIZER_COMPILE_FLAGS /fsanitize=address /Zi)
    list(APPEND SE_VPC_SANITIZER_LINK_FLAGS /INCREMENTAL:NO)

    # CMake's default Debug flags contain /RTC1 (runtime checks), which
    # the compiler rejects together with /fsanitize=address (error D8016).
    foreach(flags_var CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_DEBUG)
      string(REGEX REPLACE "/RTC[1csu]+" "" ${flags_var} "${${flags_var}}")
    endforeach()
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # Apple Clang has no standalone leak sanitizer, LeakSanitizer is part
    # of ASan on Linux only.
    if(APPLE AND "leak" IN_LIST SE_VPC_SANITIZERS)
      message(FATAL_ERROR
        "[sanitizers]: 'leak' is not supported on macOS, leak detection is "
        "not available there.")
    endif()

    string(REPLACE ";" "," san_list "${SE_VPC_SANITIZERS}")
    list(APPEND SE_VPC_SANITIZER_COMPILE_FLAGS
      -fsanitize=${san_list}
      # Readable stack traces in the reports.
      -fno-omit-frame-pointer)
    list(APPEND SE_VPC_SANITIZER_LINK_FLAGS -fsanitize=${san_list})

    if("undefined" IN_LIST SE_VPC_SANITIZERS AND SE_VPC_SANITIZE_FATAL)
      # By default UBSan only prints and continues, which CI does not notice.
      # Make the process fail on the first report.
      list(APPEND SE_VPC_SANITIZER_COMPILE_FLAGS
        -fno-sanitize-recover=undefined)
    endif()
  else()
    message(FATAL_ERROR
      "[sanitizers]: Sanitizers are not supported for "
      "${CMAKE_CXX_COMPILER_ID}.")
  endif()

  message(STATUS "[sanitizers]: Enabled: ${SE_VPC_SANITIZERS}.")

  add_compile_options(${SE_VPC_SANITIZER_COMPILE_FLAGS})
  add_link_options(${SE_VPC_SANITIZER_LINK_FLAGS})

  # Sanitizer runtimes slow things down a lot and need frame pointers, so
  # unoptimized or lightly optimized code gives the best reports.
  if(NOT MSVC AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(STATUS
      "[sanitizers]: Consider -DCMAKE_BUILD_TYPE=Debug or RelWithDebInfo for "
      "better reports.")
  endif()
endif()

# dimhotepus: MSVC AddressSanitizer links every runtime configuration (/MT,
# /MD, ...) against clang_rt.asan_dynamic-<arch>.dll since VS 2022 17.7.  It is
# not on PATH, so the executables failed to start with 0xc0000135
# (STATUS_DLL_NOT_FOUND), first when gtest_discover_tests ran vpc_tests.exe.
# Copy the runtime next to the target, the loader looks there first.
function(se_vpc_copy_sanitizer_runtime target)
  if(NOT MSVC OR NOT "address" IN_LIST SE_VPC_SANITIZERS)
    return()
  endif()

  # cl.exe lives in the same Host<arch>/<target arch> directory as the runtime
  # for the target architecture.
  get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
  file(GLOB asan_runtime_dlls
    "${compiler_dir}/clang_rt.asan_dynamic-*.dll"
    "${compiler_dir}/clang_rt.asan_dbg_dynamic-*.dll")

  if(NOT asan_runtime_dlls)
    message(WARNING
      "[sanitizers]: ASan runtime DLL not found in ${compiler_dir}, "
      "${target} may fail to start with 0xc0000135.")
    return()
  endif()

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${asan_runtime_dlls} "$<TARGET_FILE_DIR:${target}>"
    COMMENT "Copying ASan runtime next to ${target}"
    VERBATIM)
endfunction()
