// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of cycle counter timers (public/tier0/fasttimer.h).

#include <gtest/gtest.h>

#include <chrono>
#include <thread>

#include "tier0/fasttimer.h"

namespace {

TEST(FastTimer, ClockSpeedIsInitialized) {
  // CClockSpeedInit in fasttimer.cpp sets it in a static constructor: it
  // stayed 0 when the linker dropped the object file.
  EXPECT_GT(g_ClockSpeed, 0u);
  EXPECT_GT(g_ClockSpeedMicrosecondsMultiplier, 0.0);
  EXPECT_GT(g_ClockSpeedMillisecondsMultiplier, 0.0);
}

TEST(FastTimer, ScaleCyclesDoesNotOverflow) {
  // 2 hours at 3 GHz: cycles * 1000000 does not fit in 64 bits.
  constexpr uint64 kHz{3000000000ull};
  constexpr uint64 kCycles{kHz * 7200ull};

  EXPECT_EQ(SeScaleCycles(kCycles, 1000000, kHz), 7200ull * 1000000ull);
  EXPECT_EQ(SeScaleCycles(kCycles, 1000, kHz), 7200ull * 1000ull);

  // A week at 5 GHz.
  constexpr uint64 kFastHz{5000000000ull};
  constexpr uint64 kWeek{7ull * 24 * 3600};
  EXPECT_EQ(SeScaleCycles(kFastHz * kWeek, 1000000, kFastHz), kWeek * 1000000ull);
}

TEST(FastTimer, ScaleCyclesKeepsTheFraction) {
  EXPECT_EQ(SeScaleCycles(1, 1000000, 1000000), 1u);
  EXPECT_EQ(SeScaleCycles(1500000, 1000000, 1000000), 1500000u);
  // Half a cycle per unit: truncates, never rounds up.
  EXPECT_EQ(SeScaleCycles(1, 1000, 3), 333u);
  EXPECT_EQ(SeScaleCycles(0, 1000000, 3000000000ull), 0u);
}

TEST(FastTimer, ScaleCyclesByZeroFrequencyIsZero) {
  EXPECT_EQ(SeScaleCycles(123456789, 1000000, 0), 0u);
}

TEST(FastTimer, MicrosecondsRoundTrip) {
  CCycleCount cycles;
  cycles.SetMicroseconds(1000000);  // 1 second.

  EXPECT_EQ(cycles.GetMicroseconds(), 1000000u);
  EXPECT_EQ(cycles.GetUlMicroseconds(), 1000000u);
  EXPECT_EQ(cycles.GetMilliseconds(), 1000u);
  EXPECT_NEAR(cycles.GetSeconds(), 1.0, 1e-9);
}

TEST(FastTimer, LongRunningCountIsNotGarbage) {
  // Two hours worth of cycles used to wrap the 64 bit multiplication.
  CCycleCount cycles;
  cycles.m_Int64 = g_ClockSpeed * 7200ull;

  EXPECT_EQ(cycles.GetUlMicroseconds(), 7200ull * 1000000ull);
  EXPECT_NEAR(cycles.GetSeconds(), 7200.0, 1e-6);
}

TEST(FastTimer, MeasuresSleep) {
  CFastTimer timer;

  timer.Start();
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  timer.End();

  // Sleep takes at least what was asked (a bit less is allowed for clock
  // granularity), and not far more.
  const double ms{timer.GetDuration().GetMillisecondsF()};
  EXPECT_GE(ms, 40.0);
  EXPECT_LE(ms, 2000.0);
}

TEST(FastTimer, SampleIncreases) {
  CCycleCount first, second;

  first.Sample();
  std::this_thread::sleep_for(std::chrono::milliseconds(2));
  second.Sample();

  EXPECT_GT(second.m_Int64, first.m_Int64);
}

}  // namespace
