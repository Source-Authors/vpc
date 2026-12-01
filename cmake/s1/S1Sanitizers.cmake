# Sanitizers, per target.
#
#   s1_target_sanitizers(<target> SANITIZERS address undefined [FATAL ON|OFF])
#
# Supported, everything else fails at configure time with a clear message:
#
#   MSVC, clang-cl     address
#   Apple Clang        address, undefined, thread
#   GCC                address, undefined, leak, thread
#   Clang on Linux     address, undefined, leak, thread, memory
#   Other Clang        address, undefined
#
# thread can not be combined with address, leak or memory, and memory with
# address or leak.  memory needs every linked library instrumented (libc++
# included), otherwise it reports false positives.

include_guard(GLOBAL)

# Compile and link flags of `SANITIZERS`.
#   s1_sanitizer_flags(SANITIZERS <list> [FATAL ON|OFF]
#                      COMPILE_OPTIONS_VAR <var> LINK_OPTIONS_VAR <var>)
function(s1_sanitizer_flags)
  cmake_parse_arguments(PARSE_ARGV 0 arg ""
    "FATAL;COMPILE_OPTIONS_VAR;LINK_OPTIONS_VAR" "SANITIZERS")

  # address,undefined works too.
  string(REPLACE "," ";" sanitizers "${arg_SANITIZERS}")
  list(TRANSFORM sanitizers TOLOWER)
  list(REMOVE_DUPLICATES sanitizers)
  if(NOT DEFINED arg_FATAL)
    set(arg_FATAL ON)
  endif()

  if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(supported address)
    set(compiler "MSVC")
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    set(supported address undefined thread)
    set(compiler "Apple Clang")
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(supported address undefined leak thread)
    set(compiler "GCC")
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang$" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(supported address undefined leak thread memory)
    set(compiler "Clang on Linux")
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
    set(supported address undefined)
    set(compiler "Clang on ${CMAKE_SYSTEM_NAME}")
  else()
    set(supported "")
    set(compiler "${CMAKE_CXX_COMPILER_ID}")
  endif()

  foreach(sanitizer IN LISTS sanitizers)
    if(NOT sanitizer IN_LIST supported)
      list(JOIN supported ", " supported_text)
      message(FATAL_ERROR
        "[s1]: Sanitizer '${sanitizer}' is not available with ${compiler}.  "
        "Supported: ${supported_text}.")
    endif()
  endforeach()

  if("thread" IN_LIST sanitizers AND
     ("address" IN_LIST sanitizers OR "leak" IN_LIST sanitizers OR
      "memory" IN_LIST sanitizers))
    message(FATAL_ERROR
      "[s1]: 'thread' can not be combined with 'address', 'leak' or 'memory'.")
  endif()
  if("memory" IN_LIST sanitizers AND
     ("address" IN_LIST sanitizers OR "leak" IN_LIST sanitizers))
    message(FATAL_ERROR "[s1]: 'memory' can not be combined with 'address' or 'leak'.")
  endif()

  set(compile_options "")
  set(link_options "")
  if(sanitizers)
    if(compiler STREQUAL "MSVC")
      # Incremental linking is not compatible with ASan.
      list(APPEND compile_options /fsanitize=address /Zi)
      list(APPEND link_options /INCREMENTAL:NO)
    else()
      list(JOIN sanitizers "," list)
      list(APPEND compile_options -fsanitize=${list} -fno-omit-frame-pointer)
      list(APPEND link_options -fsanitize=${list})
      if("undefined" IN_LIST sanitizers AND arg_FATAL)
        # UBSan prints and goes on by default, which tests do not notice.
        list(APPEND compile_options -fno-sanitize-recover=undefined)
      endif()
      if("memory" IN_LIST sanitizers)
        list(APPEND compile_options -fsanitize-memory-track-origins=2)
      endif()
    endif()
  endif()

  if(arg_COMPILE_OPTIONS_VAR)
    set(${arg_COMPILE_OPTIONS_VAR} "${compile_options}" PARENT_SCOPE)
  endif()
  if(arg_LINK_OPTIONS_VAR)
    set(${arg_LINK_OPTIONS_VAR} "${link_options}" PARENT_SCOPE)
  endif()
endfunction()

# Instruments `target` with `SANITIZERS`.
function(s1_target_sanitizers target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "FATAL" "SANITIZERS")
  if(NOT arg_SANITIZERS)
    return()
  endif()
  if(NOT DEFINED arg_FATAL)
    set(arg_FATAL ON)
  endif()

  s1_sanitizer_flags(SANITIZERS ${arg_SANITIZERS} FATAL ${arg_FATAL}
    COMPILE_OPTIONS_VAR compile_options LINK_OPTIONS_VAR link_options)

  get_target_property(type ${target} TYPE)
  if(type STREQUAL "INTERFACE_LIBRARY")
    return()
  endif()

  target_compile_options(${target} PRIVATE ${compile_options})
  if(type STREQUAL "STATIC_LIBRARY" OR type STREQUAL "OBJECT_LIBRARY")
    # Whoever links instrumented code needs the sanitizer runtime.
    target_link_options(${target} INTERFACE ${link_options})
  else()
    target_link_options(${target} PRIVATE ${link_options})
  endif()

  string(REPLACE "," ";" sanitizers "${arg_SANITIZERS}")
  if(MSVC AND "address" IN_LIST sanitizers)
    # /RTC (runtime checks) and /fsanitize=address are incompatible (D8016).
    if(POLICY CMP0184)
      set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_CHECKS "")
    endif()
    if(type STREQUAL "EXECUTABLE")
      s1_target_copy_sanitizer_runtime(${target})
    endif()
  endif()
endfunction()

# MSVC AddressSanitizer links every runtime (/MT, /MD) against
# clang_rt.asan_dynamic-<arch>.dll since VS 2022 17.7.  It is not on PATH, so
# executables do not start (0xc0000135, STATUS_DLL_NOT_FOUND).  Copies the
# runtime next to `target`, the loader looks there first.
function(s1_target_copy_sanitizer_runtime target)
  # cl.exe is in the Host<arch>/<target arch> directory of the runtime.
  get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
  file(GLOB runtime_dlls
    "${compiler_dir}/clang_rt.asan_dynamic-*.dll"
    "${compiler_dir}/clang_rt.asan_dbg_dynamic-*.dll")

  if(NOT runtime_dlls)
    message(WARNING
      "[s1]: ASan runtime DLL not found in ${compiler_dir}, ${target} may "
      "fail to start with 0xc0000135.")
    return()
  endif()

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      ${runtime_dlls} "$<TARGET_FILE_DIR:${target}>"
    COMMENT "Copying ASan runtime next to ${target}"
    VERBATIM)
endfunction()
