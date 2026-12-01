# Target platform detection.
#
# A platform is a name (the VPC platform: linux64, winarm64, ...), a
# CMAKE_SYSTEM_NAME and an architecture.  Platforms are registered from a
# table (cmake/vpc/platforms.cmake in VPC generated trees), so a new one
# (RISC-V, a console) is a new row there and, when its architecture has
# unusual names, a row in s1_normalize_arch.

include_guard(GLOBAL)

# Normalizes architecture names compilers and systems use to x86, x86_64,
# arm64, riscv64, ...
function(s1_normalize_arch arch out_var)
  # <normalized name>:<regular expression of names>
  set(aliases
    "x86_64:^(x86_64|amd64|x64|em64t)$"
    "x86:^(x86|i[3-6]86)$"
    "arm64:^(arm64|arm64e|aarch64|armv8.*)$"
    "arm:^(arm|armv7.*)$"
    "riscv64:^(riscv64.*)$"
    "ppc64le:^(ppc64le|powerpc64le)$")

  string(TOLOWER "${arch}" lower)
  set(result "${lower}")
  foreach(alias IN LISTS aliases)
    string(FIND "${alias}" ":" colon)
    string(SUBSTRING "${alias}" 0 ${colon} name)
    math(EXPR colon "${colon} + 1")
    string(SUBSTRING "${alias}" ${colon} -1 regex)
    if(lower MATCHES "${regex}")
      set(result "${name}")
      break()
    endif()
  endforeach()
  set(${out_var} "${result}" PARENT_SCOPE)
endfunction()

# The architecture the compiler builds for.  Not the host one: Visual Studio
# -A, -m32 and CMAKE_OSX_ARCHITECTURES change it.
function(s1_target_arch out_var)
  if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    list(LENGTH CMAKE_OSX_ARCHITECTURES count)
    if(count GREATER 1)
      message(FATAL_ERROR
        "[s1]: CMAKE_OSX_ARCHITECTURES is '${CMAKE_OSX_ARCHITECTURES}'.  "
        "Architectures have their own projects: build one tree per "
        "architecture (and lipo the results), or set S1_PLATFORM.")
    endif()
    set(arch "${CMAKE_OSX_ARCHITECTURES}")
  elseif(CMAKE_CXX_COMPILER_ARCHITECTURE_ID)
    set(arch "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}")
  elseif(CMAKE_C_COMPILER_ARCHITECTURE_ID)
    set(arch "${CMAKE_C_COMPILER_ARCHITECTURE_ID}")
  else()
    set(arch "${CMAKE_SYSTEM_PROCESSOR}")
  endif()

  s1_normalize_arch("${arch}" arch)

  # A native build with -m32 keeps the 64 bit host processor.
  if(arch STREQUAL "x86_64" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(arch "x86")
  elseif(arch STREQUAL "arm64" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(arch "arm")
  endif()

  set(${out_var} "${arch}" PARENT_SCOPE)
endfunction()

# Registers a platform.
#   s1_register_platform(NAME linux64 SYSTEM Linux ARCH x86_64)
function(s1_register_platform)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "NAME;SYSTEM;ARCH" "")
  if(NOT arg_NAME OR NOT arg_SYSTEM OR NOT arg_ARCH)
    message(FATAL_ERROR "[s1]: s1_register_platform needs NAME, SYSTEM and ARCH.")
  endif()
  s1_normalize_arch("${arg_ARCH}" arch)
  set_property(GLOBAL APPEND PROPERTY S1_PLATFORMS "${arg_NAME}|${arg_SYSTEM}|${arch}")
endfunction()

# Finds the registered platform of the target.
#   s1_detect_platform(<out var> [PLATFORM <name>] [SYSTEM <system>] [ARCH <arch>])
# PLATFORM (default S1_PLATFORM) selects a platform by name, SYSTEM / ARCH
# (default: the target) select it by system and architecture.
function(s1_detect_platform out_var)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "PLATFORM;SYSTEM;ARCH" "")

  if(NOT DEFINED arg_PLATFORM)
    set(arg_PLATFORM "${S1_PLATFORM}")
  endif()
  if(NOT arg_SYSTEM)
    set(arg_SYSTEM "${CMAKE_SYSTEM_NAME}")
  endif()
  if(NOT arg_ARCH)
    s1_target_arch(arg_ARCH)
  endif()
  s1_normalize_arch("${arg_ARCH}" arch)

  get_property(platforms GLOBAL PROPERTY S1_PLATFORMS)
  set(known "")
  foreach(platform IN LISTS platforms)
    string(REPLACE "|" ";" fields "${platform}")
    list(GET fields 0 name)
    list(GET fields 1 system)
    list(GET fields 2 platform_arch)
    list(APPEND known "${name} (${system} ${platform_arch})")

    if(arg_PLATFORM)
      if(name STREQUAL arg_PLATFORM)
        set(found "${name}")
        break()
      endif()
    elseif(system STREQUAL arg_SYSTEM AND platform_arch STREQUAL arch)
      set(found "${name}")
      break()
    endif()
  endforeach()

  if(NOT found)
    list(JOIN known ", " known)
    if(arg_PLATFORM)
      set(what "platform '${arg_PLATFORM}'")
    else()
      set(what "${arg_SYSTEM} ${arch}")
    endif()
    message(FATAL_ERROR
      "[s1]: No projects for ${what}.  This tree has: ${known}.\n"
      "Generate the platform with vpc /cmake, or set S1_PLATFORM.")
  endif()

  message(STATUS "[s1]: Platform ${found} (${arg_SYSTEM} ${arch}).")
  set(${out_var} "${found}" PARENT_SCOPE)
endfunction()
