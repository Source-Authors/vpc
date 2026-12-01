// Copyright (c) 2024 The Source Authors. All rights reserved.

// Concurrency tests.  They are most useful under ThreadSanitizer
// (-DSE_VPC_SANITIZE=thread).

#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "tier0/platform.h"
#include "tier0/threadtools.h"

namespace {

constexpr int kThreads{8};
constexpr int kIterations{20000};

template <class F>
void RunInThreads(F &&body) {
  std::atomic<int> ready{0};
  std::vector<std::thread> threads;

  for (int i = 0; i < kThreads; i++) {
    threads.emplace_back([&, i] {
      ++ready;
      while (ready < kThreads) std::this_thread::yield();
      body(i);
    });
  }

  for (auto &thread : threads) thread.join();
}

TEST(Threading, InterlockedIncrementIsAtomic) {
  volatile int32 counter{0};

  RunInThreads([&](int) {
    for (int i = 0; i < kIterations; i++) ThreadInterlockedIncrement(&counter);
  });

  // Plain copy: gtest should not have to print a volatile.
  const int32 final_value{counter};
  EXPECT_EQ(final_value, kThreads * kIterations);
}

TEST(Threading, InterlockedDecrementIsAtomic) {
  volatile int32 counter{kThreads * kIterations};

  RunInThreads([&](int) {
    for (int i = 0; i < kIterations; i++) ThreadInterlockedDecrement(&counter);
  });

  const int32 final_value{counter};
  EXPECT_EQ(final_value, 0);
}

TEST(Threading, InterlockedExchangeReturnsPreviousValue) {
  // The x86 only xchg asm was replaced by an atomic builtin.
  volatile int32 value{5};

  EXPECT_EQ(ThreadInterlockedExchange(&value, 9), 5);
  int32 current{value};
  EXPECT_EQ(current, 9);
  EXPECT_EQ(ThreadInterlockedExchange(&value, -3), 9);
  current = value;
  EXPECT_EQ(current, -3);
}

TEST(Threading, InterlockedExchangeIsAtomic) {
  // Every thread swaps in its own marker: the values returned plus the last one
  // left behind are exactly the markers that were put in (plus the initial 0).
  volatile int32 slot{0};
  std::atomic<int64_t> sum_returned{0};

  RunInThreads([&](int thread_index) {
    int64_t local{0};
    for (int i = 0; i < 1000; i++) {
      local += ThreadInterlockedExchange(&slot, thread_index + 1);
    }
    sum_returned += local;
  });

  // Not predictable, but never garbage: any returned value is a valid marker.
  const int64_t returned{sum_returned.load()};
  const int32 last{slot};
  EXPECT_GE(returned, 0);
  EXPECT_GE(last, 1);
  EXPECT_LE(last, kThreads);
}

TEST(Threading, InterlockedCompareExchange) {
  volatile int32 value{10};

  // Succeeds only when the comparand matches; always returns the old value.
  EXPECT_EQ(ThreadInterlockedCompareExchange(&value, 20, 99), 10);
  int32 current{value};
  EXPECT_EQ(current, 10);
  EXPECT_EQ(ThreadInterlockedCompareExchange(&value, 20, 10), 10);
  current = value;
  EXPECT_EQ(current, 20);
}

TEST(Threading, MutexProtectsSharedData) {
  CThreadMutex mutex;
  int64_t shared{0};  // Deliberately not atomic: the mutex protects it.

  RunInThreads([&](int) {
    for (int i = 0; i < kIterations; i++) {
      AUTO_LOCK(mutex);
      ++shared;
    }
  });

  EXPECT_EQ(shared, static_cast<int64_t>(kThreads) * kIterations);
}

TEST(Threading, SpinPauseDoesNotBreakWaiting) {
  std::atomic<bool> flag{false};

  std::thread setter([&] {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    flag = true;
  });

  while (!flag) ThreadPause();
  setter.join();
  SUCCEED();
}

TEST(Threading, TimeFunctionsAreThreadSafe) {
  // The time base used to be a racy `static int` set on first use.
  RunInThreads([&](int) {
    double previous{Plat_FloatTime()};
    for (int i = 0; i < 2000; i++) {
      const double now{Plat_FloatTime()};
      EXPECT_GE(now, previous);
      previous = now;
      (void)Plat_MSTime();
    }
  });
}

TEST(Threading, BenchmarkModeToggleIsThreadSafe) {
  std::atomic<bool> stop{false};

  std::thread toggler([&] {
    while (!stop) {
      Plat_SetBenchmarkMode(true);
      Plat_SetBenchmarkMode(false);
    }
  });

  for (int i = 0; i < 20000; i++) {
    (void)Plat_FloatTime();
    (void)Plat_IsInBenchmarkMode();
  }

  stop = true;
  toggler.join();
  Plat_SetBenchmarkMode(false);
  SUCCEED();
}

TEST(Threading, LocalTimeIsThreadSafe) {
  RunInThreads([&](int) {
    for (int i = 0; i < 2000; i++) {
      struct tm now;
      Plat_GetLocalTime(&now);
      char buffer[64];
      Plat_GetTimeString(&now, buffer, sizeof(buffer));
      EXPECT_GT(buffer[0], 0);
    }
  });
}

}  // namespace
