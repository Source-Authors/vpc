// Copyright Valve Corporation, All rights reserved.

#include "greeter/greeter.h"

#include <cstdio>

#include "mathlib/mathlib.h"

// Written by the custom build step of greeting.in.
#include "greeting.h"

namespace greeter {

int Greet(const char *name, char *out, int size) {
  const int length{std::snprintf(out, static_cast<size_t>(size),
                                 GREETER_GREETING ", %s! %d", name,
                                 mathlib::Scale(21))};
  return length < size ? length : -1;
}

}  // namespace greeter
