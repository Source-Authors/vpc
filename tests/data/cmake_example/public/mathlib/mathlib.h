// Copyright Valve Corporation, All rights reserved.
//
// Static library of the vpc /cmake example.

#ifndef EXAMPLE_MATHLIB_MATHLIB_H_
#define EXAMPLE_MATHLIB_MATHLIB_H_

namespace mathlib {

// value * MATHLIB_SCALE, a definition of the mathlib project.
int Scale(int value);

// Comes from mathlib_debug.cpp, which the scripts build in Debug only.
bool IsDebugBuild();

// Architecture of the project data CMake picked: x86, x64 or arm64.
const char *Architecture();

}  // namespace mathlib

#endif  // !EXAMPLE_MATHLIB_MATHLIB_H_
