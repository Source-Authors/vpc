// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of math helpers (public/mathlib).

#include <gtest/gtest.h>

#include <cmath>

#include "mathlib/mathlib.h"

namespace {

TEST(MathLib, RoundFloatToIntRoundsToNearest) {
  // It used to truncate on GCC and Clang (a branch guarded by a macro that does
  // not exist), but round on MSVC: the result depended on the compiler.
  EXPECT_EQ(RoundFloatToInt(2.4f), 2);
  EXPECT_EQ(RoundFloatToInt(2.6f), 3);
  EXPECT_EQ(RoundFloatToInt(-2.4f), -2);
  EXPECT_EQ(RoundFloatToInt(-2.6f), -3);
  EXPECT_EQ(RoundFloatToInt(0.0f), 0);
  EXPECT_EQ(RoundFloatToInt(1000000.4f), 1000000);
}

TEST(MathLib, RoundFloatToIntTiesGoToEven) {
  // The default FPU rounding mode (and fistp on MSVC) rounds halves to even.
  EXPECT_EQ(RoundFloatToInt(0.5f), 0);
  EXPECT_EQ(RoundFloatToInt(1.5f), 2);
  EXPECT_EQ(RoundFloatToInt(2.5f), 2);
  EXPECT_EQ(RoundFloatToInt(3.5f), 4);
  EXPECT_EQ(RoundFloatToInt(-0.5f), 0);
  EXPECT_EQ(RoundFloatToInt(-1.5f), -2);
  EXPECT_EQ(RoundFloatToInt(-2.5f), -2);
}

TEST(MathLib, RoundFloatToByteClamps) {
  EXPECT_EQ(RoundFloatToByte(0.0f), 0);
  EXPECT_EQ(RoundFloatToByte(100.4f), 100);
  EXPECT_EQ(RoundFloatToByte(100.6f), 101);
  EXPECT_EQ(RoundFloatToByte(255.0f), 255);
}

TEST(MathLib, RoundFloatToUnsignedLong) {
  // The GCC path wrote 4 bytes into an 8 byte buffer and read 8 back.
  EXPECT_EQ(RoundFloatToUnsignedLong(0.0f), 0u);
  EXPECT_EQ(RoundFloatToUnsignedLong(3.4f), 3u);
  EXPECT_EQ(RoundFloatToUnsignedLong(3.6f), 4u);
  EXPECT_EQ(RoundFloatToUnsignedLong(65536.0f), 65536u);
  EXPECT_EQ(RoundFloatToUnsignedLong(2000000000.0f), 2000000000u);
}

TEST(MathLib, IsIntegralValue) {
  EXPECT_TRUE(IsIntegralValue(3.0f));
  EXPECT_TRUE(IsIntegralValue(-7.0f));
  EXPECT_FALSE(IsIntegralValue(3.25f));
}

TEST(MathLib, FastSqrtMatchesLibm) {
  for (float x : {0.0f, 1.0f, 2.0f, 4.0f, 9.0f, 16.0f, 100.0f, 12345.0f}) {
    EXPECT_NEAR(FastSqrt(x), std::sqrt(x), std::sqrt(x) * 1e-5 + 1e-6) << x;
  }
}

TEST(MathLib, FastRSqrtApproximates) {
  // The estimate has a relative error of about 1/4096 on SSE.
  for (float x : {1.0f, 2.0f, 4.0f, 9.0f, 100.0f, 12345.0f}) {
    const double expected{1.0 / std::sqrt(x)};
    EXPECT_NEAR(FastRSqrtFast(x), expected, expected * 2e-3) << x;
  }
}

}  // namespace
