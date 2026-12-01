// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of platform helpers (tier0/platform_posix.cpp and friends).

#include <gtest/gtest.h>

#include <chrono>
#include <cstring>
#include <ctime>
#include <limits>
#include <string>
#include <thread>

#include "tier0/icommandline.h"
#include "tier0/memalloc.h"
#include "tier0/platform.h"

#ifdef POSIX
// Defined in tier0/platform_posix.cpp.
PLATFORM_INTERFACE void Plat_SetCommandLineArgs(char **argv, int argc);
PLATFORM_INTERFACE bool Is64BitOS();
#endif

namespace {

TEST(Platform, FloatTimeIsMonotonic) {
  double previous{Plat_FloatTime()};
  EXPECT_GE(previous, 0.0);

  for (int i = 0; i < 1000; i++) {
    const double now{Plat_FloatTime()};
    ASSERT_GE(now, previous);
    previous = now;
  }
}

TEST(Platform, FloatTimeMeasuresSleep) {
  const double start{Plat_FloatTime()};
  std::this_thread::sleep_for(std::chrono::milliseconds(60));
  const double elapsed{Plat_FloatTime() - start};

  EXPECT_GE(elapsed, 0.05);
  EXPECT_LE(elapsed, 5.0);
}

TEST(Platform, MSTimeMeasuresSleep) {
  const uint32 start{Plat_MSTime()};
  std::this_thread::sleep_for(std::chrono::milliseconds(60));
  const uint32 elapsed{Plat_MSTime() - start};

  EXPECT_GE(elapsed, 50u);
  EXPECT_LE(elapsed, 5000u);
}

TEST(Platform, BenchmarkModeFakesTime) {
  ASSERT_FALSE(Plat_IsInBenchmarkMode());

  Plat_SetBenchmarkMode(true);
  EXPECT_TRUE(Plat_IsInBenchmarkMode());

  // Deterministic: each query advances by exactly 1/66 s.
  const double first{Plat_FloatTime()};
  const double second{Plat_FloatTime()};
  EXPECT_NEAR(second - first, 1.0 / 66.0, 1e-9);

  Plat_SetBenchmarkMode(false);
  EXPECT_FALSE(Plat_IsInBenchmarkMode());

  // Real time again, far from the fake one.
  const double real{Plat_FloatTime()};
  EXPECT_GE(real, 0.0);
}

TEST(Platform, AscTimeFormatsEpoch) {
  struct tm tm_value;
  Plat_gmtime(uint64{0}, &tm_value);

  char buffer[32];
  ASSERT_TRUE(Plat_asctime(&tm_value, buffer, sizeof(buffer)) != nullptr);
  EXPECT_STREQ(buffer, "Thu Jan  1 00:00:00 1970\n");
}

TEST(Platform, AscTimeRejectsSmallBuffer) {
  struct tm tm_value;
  Plat_gmtime(uint64{0}, &tm_value);

  // asctime needs 26 bytes.  It used to ignore the size and overflow.
  char buffer[32];
  std::memset(buffer, 'x', sizeof(buffer));

  EXPECT_TRUE(Plat_asctime(&tm_value, buffer, 8) == nullptr);
  // Nothing written.
  for (const char c : buffer) EXPECT_EQ(c, 'x');
}

TEST(Platform, CTimeRejectsSmallBuffer) {
  const time_t now{0};

  char buffer[32];
  std::memset(buffer, 'x', sizeof(buffer));

  EXPECT_TRUE(Plat_ctime(&now, buffer, 8) == nullptr);
  for (const char c : buffer) EXPECT_EQ(c, 'x');

  EXPECT_TRUE(Plat_ctime(&now, buffer, sizeof(buffer)) != nullptr);
  EXPECT_GT(std::strlen(buffer), 20u);
}

TEST(Platform, GmTimeConvertsEpoch) {
  struct tm tm_value;
  std::memset(&tm_value, 0xff, sizeof(tm_value));
  Plat_gmtime(uint64{86400ull * 365}, &tm_value);

  // 1971-01-01 00:00:00 UTC.
  EXPECT_EQ(tm_value.tm_year, 71);
  EXPECT_EQ(tm_value.tm_mon, 0);
  EXPECT_EQ(tm_value.tm_mday, 1);
  EXPECT_EQ(tm_value.tm_hour, 0);
}

TEST(Platform, GmTimeSurvivesAbsurdTime) {
  struct tm tm_value;
  // Far beyond the year 292 billion: gmtime fails.  Used to dereference the
  // null result.
  Plat_gmtime(~uint64{0}, &tm_value);
  SUCCEED();
}

TEST(Platform, TimeStringHonorsBufferSize) {
  struct tm tm_value;
  Plat_gmtime(uint64{0}, &tm_value);

  char buffer[8];
  std::memset(buffer, 'x', sizeof(buffer));
  Plat_GetTimeString(&tm_value, buffer, static_cast<int>(sizeof(buffer)));

  // Truncated and terminated.
  EXPECT_EQ(buffer[sizeof(buffer) - 1], '\0');
  EXPECT_EQ(std::strncmp(buffer, "Thu Jan ", 7), 0);
}

TEST(Platform, TimeStringWithNoRoomDoesNotWrite) {
  struct tm tm_value;
  Plat_gmtime(uint64{0}, &tm_value);

  // pOut[nMaxBytes - 1] used to be written for nMaxBytes == 0: out of bounds.
  char buffer[4] = {'a', 'b', 'c', 'd'};
  Plat_GetTimeString(&tm_value, buffer + 1, 0);
  Plat_GetTimeString(&tm_value, buffer + 1, -5);

  EXPECT_EQ(buffer[0], 'a');
  EXPECT_EQ(buffer[1], 'b');
}

TEST(Platform, LocalTimeIsCurrent) {
  struct tm local;
  Plat_GetLocalTime(&local);

  const time_t now{time(nullptr)};
  struct tm expected;
  ASSERT_TRUE(Plat_localtime(&now, &expected) != nullptr);

  EXPECT_EQ(local.tm_year, expected.tm_year);
  EXPECT_EQ(local.tm_mon, expected.tm_mon);
}

TEST(Platform, WideCompareIgnoresCase) {
  // On POSIX _wcsicmp was defined as the case sensitive wcscmp.
  EXPECT_EQ(_wcsicmp(L"Hello", L"hELLO"), 0);
  EXPECT_EQ(_wcsicmp(L"", L""), 0);
  EXPECT_LT(_wcsicmp(L"apple", L"Banana"), 0);
  EXPECT_GT(_wcsicmp(L"Cherry", L"banana"), 0);
  EXPECT_NE(_wcsicmp(L"abc", L"abcd"), 0);
}

TEST(Platform, ApproximateMemoryUsage) {
  const size_t usage{ApproximateProcessMemoryUsage()};
#ifdef LINUX
  // At least this test binary.  The value is the virtual size, which sanitizers
  // inflate to ~100 TB, so only check it did not wrap around: the old code read
  // pages into an int and multiplied by 4096, which overflowed above 2 GiB.
  EXPECT_GT(usage, 1024u * 1024u);
  EXPECT_LT(usage, std::numeric_limits<size_t>::max() / 2);
#else
  (void)usage;
#endif
}

TEST(Platform, DebugSessionQueryDoesNotCrash) {
  // The answer depends on how the tests are run.
  (void)Plat_IsInDebugSession();
  SUCCEED();
}

#ifdef POSIX
TEST(Platform, Is64BitOSMatchesProcess) {
  if constexpr (sizeof(void *) == 8) {
    EXPECT_TRUE(Is64BitOS());
  } else {
    // A 32 bit process may run on either.
    (void)Is64BitOS();
  }
}

TEST(Platform, CommandLineJoinsArgumentsWithSpaces) {
  // Remember and restore: other tests (and vpc) read the command line.
  const std::string saved{Plat_GetCommandLine()};

  char arg0[] = "vpc";
  char arg1[] = "/mksln";
  char arg2[] = "out";
  char *argv[] = {arg0, arg1, arg2};
  Plat_SetCommandLineArgs(argv, 3);

  // Used to be "vpc/mkslnout".
  EXPECT_STREQ(Plat_GetCommandLine(), "vpc /mksln out");

  Plat_SetCommandLine(saved.c_str());
}

TEST(Platform, CommandLineIsTruncatedSafely) {
  const std::string saved{Plat_GetCommandLine()};

  const std::string long_arg(3000, 'a');
  std::string copy{long_arg};
  char arg0[] = "vpc";
  char *argv[] = {arg0, copy.data(), copy.data()};
  Plat_SetCommandLineArgs(argv, 3);

  const size_t length{std::strlen(Plat_GetCommandLine())};
  EXPECT_LT(length, 2048u);
  EXPECT_GT(length, 1000u);

  Plat_SetCommandLine(saved.c_str());
}

TEST(Platform, CommandLineIgnoresNullArguments) {
  const std::string saved{Plat_GetCommandLine()};

  char arg0[] = "vpc";
  char *argv[] = {arg0, nullptr};
  Plat_SetCommandLineArgs(argv, 2);
  EXPECT_STREQ(Plat_GetCommandLine(), "vpc");

  Plat_SetCommandLine(nullptr);
  EXPECT_STREQ(Plat_GetCommandLine(), "");

  Plat_SetCommandLine(saved.c_str());
}
#endif

}  // namespace
