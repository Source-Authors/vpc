// Copyright Valve Corporation, All rights reserved.
//
// Built in Debug only (excluded from Release in mathlib.vpc).

#include "mathlib/mathlib.h"

#if !defined(EXAMPLE_DEBUG)
#error "mathlib_debug.cpp is built in Debug only."
#endif

namespace mathlib {

bool IsDebugBuild() { return true; }

}  // namespace mathlib
