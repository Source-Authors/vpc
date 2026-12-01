// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of CPU information (tier0/cpu.cpp, tier0/cpu_posix.cpp).

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>
#include <vector>

#include "tier0/platform.h"

#ifdef POSIX
// Defined in tier0/cpu_posix.cpp, there is no public header.
extern uint64 CalculateCPUFreq();
#endif

namespace {

TEST(Cpu, InformationIsFilledIn) {
  const CPUInformation &info{GetCPUInformation()};

  EXPECT_EQ(info.m_Size, static_cast<int>(sizeof(info)));
  EXPECT_GE(info.m_nLogicalProcessors, 1);
  EXPECT_GE(info.m_nPhysicalProcessors, 1);
  EXPECT_LE(info.m_nPhysicalProcessors, info.m_nLogicalProcessors);
  EXPECT_GT(info.m_Speed, 0);
  ASSERT_TRUE(info.m_szProcessorID != nullptr);
  EXPECT_GT(std::strlen(info.m_szProcessorID), 0u);
}

TEST(Cpu, HyperThreadingMatchesCounts) {
  const CPUInformation &info{GetCPUInformation()};

  // Machines that report no topology (containers, arm64) used to claim
  // hyper threading with 0 physical processors.
  EXPECT_EQ(info.m_bHT, info.m_nPhysicalProcessors < info.m_nLogicalProcessors);
}

TEST(Cpu, InformationIsTheSameObject) {
  EXPECT_EQ(&GetCPUInformation(), &GetCPUInformation());
}

TEST(Cpu, ReportedOnlyOnX86Features) {
  const CPUInformation &info{GetCPUInformation()};

#if defined(SE_ARCH_X86_64)
  // Every x86-64 CPU has SSE2, MMX and the time stamp counter.
  EXPECT_TRUE(info.m_bSSE);
  EXPECT_TRUE(info.m_bSSE2);
  EXPECT_TRUE(info.m_bMMX);
  EXPECT_TRUE(info.m_bRDTSC);
#elif defined(SE_ARCH_ARM64)
  // No CPUID: x86 features are never reported.
  EXPECT_FALSE(info.m_bSSE);
  EXPECT_FALSE(info.m_bSSE2);
  EXPECT_FALSE(info.m_bRDTSC);
#else
  (void)info;
#endif
}

TEST(Cpu, ConcurrentFirstUseIsSafe) {
  // Run under ThreadSanitizer: GetCPUInformation used to race when two threads
  // asked at once.  The function is initialized once already by other tests, so
  // this mostly checks the steady state, still a cheap data race canary.
  constexpr int kThreads{8};
  std::atomic<int> ready{0};
  std::atomic<const CPUInformation *> first{nullptr};
  std::atomic<bool> all_same{true};

  std::vector<std::thread> threads;
  for (int i = 0; i < kThreads; i++) {
    threads.emplace_back([&] {
      ++ready;
      while (ready < kThreads) std::this_thread::yield();

      const CPUInformation *info{&GetCPUInformation()};
      const CPUInformation *expected{nullptr};
      if (!first.compare_exchange_strong(expected, info) && expected != info) {
        all_same = false;
      }
    });
  }
  for (auto &thread : threads) thread.join();

  EXPECT_TRUE(all_same);
}

#ifdef POSIX
TEST(Cpu, CycleCounterFrequencyIsSane) {
  const uint64 frequency{CalculateCPUFreq()};

  // The lowest real counter is 1 MHz, the highest a few GHz.
  EXPECT_GE(frequency, 1000000u);
  EXPECT_LE(frequency, 100000000000ull);

  // And consistent between calls.
  const uint64 again{CalculateCPUFreq()};
  const double ratio{static_cast<double>(again) / static_cast<double>(frequency)};
  EXPECT_NEAR(ratio, 1.0, 0.25);
}

TEST(Cpu, CycleCounterFrequencyMatchesTheClock) {
  // The counter rate has to convert counter ticks into real time: measure
  // 50 ms with it and compare with the steady clock.
  const uint64 frequency{CalculateCPUFreq()};

  const auto t0 = std::chrono::steady_clock::now();
  const uint64 c0{SeReadCycleCounter()};
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  const uint64 c1{SeReadCycleCounter()};
  const auto t1 = std::chrono::steady_clock::now();

  const double elapsed{std::chrono::duration<double>(t1 - t0).count()};
  const double measured{static_cast<double>(c1 - c0) /
                        static_cast<double>(frequency)};

  // Loose: CI machines are noisy, but a wrong frequency is off by a lot.
  EXPECT_NEAR(measured / elapsed, 1.0, 0.35);
}
#endif

}  // namespace
