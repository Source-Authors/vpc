// Copyright Valve Corporation, All rights reserved.
//
// Links the exported s1::greeter and s1::mathlib targets.

#include <cstdio>
#include <cstring>

#include "greeter/greeter.h"
#include "mathlib/mathlib.h"

int main() {
  char text[64];
  if (greeter::Greet("consumer", text, sizeof(text)) < 0) return 1;
  std::printf("%s, %d\n", text, mathlib::Scale(5));
  return std::strcmp(text, "Hello, consumer! 42") == 0 ? 0 : 2;
}
