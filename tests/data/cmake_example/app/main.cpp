// Copyright Valve Corporation, All rights reserved.
//
// Executable of the vpc /cmake example, uses both libraries.

#include <cstdio>
#include <cstring>

#include "greeter/greeter.h"
#include "mathlib/mathlib.h"

int main() {
  char text[64];
  if (greeter::Greet("vpc", text, sizeof(text)) < 0) return 1;

  std::printf("%s (%s, %s)\n", text, mathlib::Architecture(),
              mathlib::IsDebugBuild() ? "debug" : "release");
  return std::strcmp(text, "Hello, vpc! 42") == 0 ? 0 : 2;
}
