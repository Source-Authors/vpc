// Copyright Valve Corporation, All rights reserved.
//
// Purpose: determine the cycle counter speed on POSIX systems (Linux, macOS).

#include <sys/types.h>
#include <sys/time.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "tier0/platform.h"

namespace {

#if defined(__APPLE__)
// Intel Macs only: there is no CPU frequency on Apple silicon.
uint64 GetCPUFreqFromSystem() {
  uint64 frequency{0};
  size_t len{sizeof(frequency)};

  if (sysctlbyname("machdep.tsc.frequency", &frequency, &len, nullptr, 0) ==
          0 &&
      frequency != 0) {
    return frequency;
  }

  frequency = 0;
  len = sizeof(frequency);
  if (sysctlbyname("hw.cpufrequency", &frequency, &len, nullptr, 0) != 0) {
    return 0;
  }

  return frequency;
}
#else
// Reads "cpu MHz" from /proc/cpuinfo.  Not every machine has it: arm64 and
// many virtual machines and containers do not report it.
uint64 GetCPUFreqFromSystem() {
  FILE *fp{fopen("/proc/cpuinfo", "r")};
  if (!fp) return 0;

  double mhz{0};
  char line[1024];
  while (fgets(line, sizeof(line), fp) != nullptr) {
    if (strstr(line, "cpu MHz") == nullptr) continue;

    // Ignore all characters in line up to ':'.
    const char *s{strchr(line, ':')};
    if (s && sscanf(s + 1, "%lf", &mhz) == 1) break;
  }

  fclose(fp);

  return mhz > 0 ? static_cast<uint64>(mhz * 1000000.0) : 0;
}
#endif

// Measures how fast the cycle counter ticks against the monotonic clock.
// Returns 0 on failure.
uint64 MeasureCycleCounterFrequency() {
  using Clock = std::chrono::steady_clock;

  constexpr int kSamples{3};
  constexpr auto kWindow = std::chrono::milliseconds(5);

  uint64 measured[kSamples];
  int count{0};

  for (int i = 0; i < kSamples; i++) {
    const auto start_time = Clock::now();
    const uint64 start_cycles{SeReadCycleCounter()};

    std::this_thread::sleep_for(kWindow);

    const auto end_time = Clock::now();
    const uint64 end_cycles{SeReadCycleCounter()};

    // Measure the time that really passed: sleeping can overshoot.
    const int64 nanoseconds{
        std::chrono::duration_cast<std::chrono::nanoseconds>(end_time -
                                                             start_time)
            .count()};
    if (nanoseconds <= 0 || end_cycles <= start_cycles) continue;

    // cycles * 1e9 stays within 64 bits for any counter below ~18 GHz*1 s.
    measured[count++] = (end_cycles - start_cycles) * 1000000000ull /
                        static_cast<uint64>(nanoseconds);
  }

  if (count == 0) return 0;

  // The median is robust against one sample hit by a scheduler hiccup.
  std::sort(measured, measured + count);
  return measured[count / 2];
}

}  // namespace

// Returns the frequency, in Hz, at which SeReadCycleCounter() ticks.  Never
// returns 0.
uint64 CalculateCPUFreq() {
  // Some architectures define the rate of the counter (ARM64) or the counter
  // is a plain nanosecond clock.
  if (const uint64 known{SeCycleCounterFrequency()}; known != 0) {
    return known;
  }

  // Allow the user to override it, useful when the measurement is unreliable.
  // This is only honoured when the counter is a time stamp counter.
  if (const char *mhz{getenv("CPU_MHZ")}; mhz != nullptr) {
    char *end{nullptr};
    errno = 0;
    const unsigned long value{strtoul(mhz, &end, 10)};
    if (errno == 0 && end != mhz && *end == '\0' && value > 0 &&
        value <= 100000) {
      return static_cast<uint64>(value) * 1000000ull;
    }
  }

  const uint64 measured{MeasureCycleCounterFrequency()};

  // Some CPUs have broken counters that tick very slowly or unevenly: do not
  // trust anything below 10 MHz.
  if (measured >= 10000000ull) return measured;

  if (const uint64 reported{GetCPUFreqFromSystem()}; reported != 0) {
    return reported;
  }

  // Last resort so that nobody divides by zero: assume a 1 GHz counter.
  return 1000000000ull;
}
