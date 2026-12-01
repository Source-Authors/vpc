// Copyright Valve Corporation, All rights reserved.

#include "mathlib/mathlib.h"

// The project data of the platform CMake picked must match the compiler.
#if defined(EXAMPLE_ARM64)
#if !(defined(__aarch64__) || defined(_M_ARM64))
#error "ARM64 project data, but the compiler does not target ARM64."
#endif
#elif defined(EXAMPLE_X64)
#if !(defined(__x86_64__) || defined(_M_X64))
#error "x86-64 project data, but the compiler does not target x86-64."
#endif
#elif defined(EXAMPLE_X86)
#if !(defined(__i386__) || defined(_M_IX86))
#error "x86 project data, but the compiler does not target x86."
#endif
#else
#error "No architecture definition, the project data is not for this platform."
#endif

#if defined(EXAMPLE_WINDOWS) != defined(_WIN32)
#error "Windows project data for another system, or the other way around."
#endif

#if !defined(EXAMPLE_DEBUG) && !defined(EXAMPLE_RELEASE)
#error "No configuration definition."
#endif

namespace mathlib {

int Scale(int value) { return value * MATHLIB_SCALE; }

#if !defined(EXAMPLE_DEBUG)
bool IsDebugBuild() { return false; }
#endif

const char *Architecture() {
#if defined(EXAMPLE_ARM64)
  return "arm64";
#elif defined(EXAMPLE_X64)
  return "x64";
#else
  return "x86";
#endif
}

}  // namespace mathlib
