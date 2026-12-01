// Copyright Valve Corporation, All rights reserved.

// The include directory and the definitions come from the build options of
// mathlib (SUBJECT of s1_add_cxx_test).
#include "mathlib/mathlib.h"

#include <cstring>

#include <gtest/gtest.h>

TEST(Mathlib, ScalesByTheProjectDefinition) {
  EXPECT_EQ(mathlib::Scale(3), 3 * MATHLIB_SCALE);
}

TEST(Mathlib, ConfigurationMatchesTheBuildOptions) {
#if defined(EXAMPLE_DEBUG)
  EXPECT_TRUE(mathlib::IsDebugBuild());
#else
  EXPECT_FALSE(mathlib::IsDebugBuild());
#endif
}

TEST(Mathlib, ArchitectureMatchesTheBuildOptions) {
#if defined(EXAMPLE_ARM64)
  EXPECT_STREQ(mathlib::Architecture(), "arm64");
#elif defined(EXAMPLE_X64)
  EXPECT_STREQ(mathlib::Architecture(), "x64");
#else
  EXPECT_STREQ(mathlib::Architecture(), "x86");
#endif
}
