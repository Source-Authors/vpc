# Compiler options of the vpc targets, collected in an interface library.
#
# Options used to be appended to the global CMAKE_CXX_FLAGS, so they leaked
# into every dependency (googletest got -Werror and /WX and failed to build
# on new compilers).  An interface target applies them to our own targets
# only.

option(SE_VPC_WARNINGS_AS_ERRORS
  "Treat compiler (and MSVC linker) warnings as errors." OFF)

add_library(vpc_compile_options INTERFACE)

target_compile_definitions(vpc_compile_options
  INTERFACE
    NO_PERFORCE
    STANDALONE_VPC=1
    STATIC_TIER0=1
    STATIC_VSTDLIB=1
    "$<$<CONFIG:Debug>:_DEBUG>"
    "$<$<CONFIG:Debug>:DEBUG>"
)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  target_compile_definitions(vpc_compile_options
    INTERFACE PLATFORM_64BITS=1 X64BITS=1)
endif()

if(MSVC)
  # COMPILER_MSVC64 selects the intrinsics based code paths and is used
  # for 32 bit MSVC builds too: COMPILER_MSVC32 enables legacy inline
  # asm paths that are not valid on x64 / ARM64.
  target_compile_definitions(vpc_compile_options
    INTERFACE COMPILER_MSVC=1 COMPILER_MSVC64=1)

  target_compile_options(vpc_compile_options
    INTERFACE
      # Highest warning level.
      /W4
      # Enable Secure Development Lifecycle checks.
      /sdl
      # Ignore not so interesting warnings.
      # C4127: conditional expression is constant
      # C4201: nonstandard extension used : nameless struct/union
      # C4324: structure was padded due to alignment specifier
      /wd4127 /wd4201 /wd4324
      # Enable C++ + SEH exceptions.
      /EHa
      # Enable multiprocessor compilation.
      /MP
      # Enable intrinsic functions.
      /Oi
      # Enable Control Flow Guard.
      /guard:cf
      # Use stricter C++ standard behavior.
      /permissive-
      # Enforce type conversion rules.
      /Zc:rvalueCast
  )

  # dimhotepus: CMake's default MSVC flags have /EHsc, the options above /EHa:
  # cl warned D9025 "overriding '/EHs' with '/EHa'" on every file.  Every vpc
  # target gets /EHa from here (vpc_core links this), googletest sets its own
  # exception flags.
  foreach(flags_var CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_DEBUG
                    CMAKE_CXX_FLAGS_RELEASE CMAKE_CXX_FLAGS_RELWITHDEBINFO
                    CMAKE_CXX_FLAGS_MINSIZEREL)
    string(REGEX REPLACE "(^| )[/-]EH[acrs-]*" "\\1"
      ${flags_var} "${${flags_var}}")
  endforeach()

  # dimhotepus: /guard:ehcont is available for x64 only, other targets
  # (x86, ARM64) reject or ignore it with a warning.
  if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64" OR
     (NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID AND CMAKE_SIZEOF_VOID_P EQUAL 8
      AND CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x64|x86_64"))
    target_compile_options(vpc_compile_options INTERFACE /guard:ehcont)
  endif()

  if(SE_VPC_WARNINGS_AS_ERRORS)
    target_compile_options(vpc_compile_options INTERFACE /WX)
    target_link_options(vpc_compile_options INTERFACE /WX)
  endif()

  if(SE_VPC_ENABLE_PDB_IN_RELEASE)
    target_compile_options(vpc_compile_options INTERFACE "$<$<CONFIG:Release>:/Zi>")
    target_link_options(vpc_compile_options
      INTERFACE
        "$<$<CONFIG:Release>:/DEBUG>"
        "$<$<CONFIG:Release>:/OPT:REF>"
        "$<$<CONFIG:Release>:/OPT:ICF>")
  endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_definitions(vpc_compile_options INTERFACE COMPILER_GCC=1)
  else()
    target_compile_definitions(vpc_compile_options INTERFACE COMPILER_CLANG=1)
  endif()

  target_compile_options(vpc_compile_options
    INTERFACE
      -Wall
      -Wextra
      # Ignore not so interesting warnings.
      -Wno-unused-parameter
      -Wno-array-bounds
      -Wno-overloaded-virtual
      -Wno-invalid-offsetof
      # Enable C++ exceptions.
      -fexceptions
  )

  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
    target_compile_options(vpc_compile_options
      INTERFACE -Wno-gnu-null-pointer-arithmetic)
  endif()

  # 32 bit x86 GCC / Clang use the x87 FPU by default, which keeps extra precision:
  # float math differs from x86-64 / ARM64 and rounding helpers (lrintf) behave
  # differently.  Use SSE2 like every other target.
  # Also match x86_64 / AMD64 hosts.  A native (not cross) build with -m32 keeps
  # CMAKE_SYSTEM_PROCESSOR = x86_64 (CMake overwrites a -DCMAKE_SYSTEM_PROCESSOR=i686
  # from the command line with the host value), so SSE was never enabled and GCC
  # failed with -Werror=psabi on SSE intrinsics.  4 byte pointers + x86 family host
  # means 32 bit x86 target.
  if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND
     CMAKE_SYSTEM_PROCESSOR MATCHES "^(i[3-6]86|x86|x86_64|AMD64|amd64)$")
    target_compile_options(vpc_compile_options INTERFACE -msse2 -mfpmath=sse)
  endif()

  if(SE_VPC_WARNINGS_AS_ERRORS)
    target_compile_options(vpc_compile_options INTERFACE -Werror)
  endif()
endif()

# Platform macros are normally derived by tier0/platform.h too, but be explicit.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_compile_definitions(vpc_compile_options INTERFACE LINUX=1 _LINUX=1)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  target_compile_definitions(vpc_compile_options INTERFACE OSX=1 _OSX=1)
endif()

if(CMAKE_SYSTEM_NAME MATCHES "Linux|Darwin")
  target_compile_definitions(vpc_compile_options INTERFACE POSIX=1 _POSIX=1)
endif()

# <malloc.h> exists on Linux only, macOS has <malloc/malloc.h>.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_compile_definitions(vpc_compile_options
    INTERFACE HAVE_USR_INCLUDE_MALLOC_H=1)
endif()

# Test hook: compile the portable (non-x86, non-ARM64) fallbacks everywhere, so
# they are exercised on the architectures CI has.
option(SE_VPC_FORCE_PORTABLE_ARCH
  "Use portable fallbacks instead of architecture specific code (for tests)." OFF)
if(SE_VPC_FORCE_PORTABLE_ARCH)
  target_compile_definitions(vpc_compile_options
    INTERFACE SE_FORCE_PORTABLE_ARCH=1)
endif()
