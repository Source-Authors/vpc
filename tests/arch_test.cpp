// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of the architecture helpers in tier0/arch.h.

#include <gtest/gtest.h>

#include <cstring>

#include "tier0/arch.h"

namespace {

TEST(Arch, AtMostOneArchitectureIsSelected) {
  int count{0};
#ifdef SE_ARCH_X86_64
  ++count;
#endif
#ifdef SE_ARCH_X86_32
  ++count;
#endif
#ifdef SE_ARCH_ARM64
  ++count;
#endif
#ifdef SE_ARCH_ARM32
  ++count;
#endif
  EXPECT_LE(count, 1);

#ifdef SE_FORCE_PORTABLE_ARCH
  EXPECT_EQ(count, 0);
#endif
}

TEST(Arch, X86MacroMatchesX86Flavours) {
  bool is_x86{false};
#if defined(SE_ARCH_X86_64) || defined(SE_ARCH_X86_32)
  is_x86 = true;
#endif

  bool x86_macro{false};
#ifdef SE_ARCH_X86
  x86_macro = true;
#endif
  EXPECT_EQ(is_x86, x86_macro);
}

TEST(Arch, CycleCounterNeverGoesBackwards) {
  uint64_t previous{SeReadCycleCounter()};

  for (int i = 0; i < 100000; i++) {
    const uint64_t now{SeReadCycleCounter()};
    ASSERT_GE(now, previous);
    previous = now;
  }
}

TEST(Arch, CycleCounterAdvances) {
  const uint64_t start{SeReadCycleCounter()};

  uint64_t now{start};
  // Spin for a while: a counter stuck at a constant is a broken counter.
  for (int i = 0; i < 10000000 && now == start; i++) {
    now = SeReadCycleCounter();
  }

  EXPECT_GT(now, start);
}

TEST(Arch, CycleCounterFrequencyIsKnownOnlyWhereDefined) {
  const uint64_t frequency{SeCycleCounterFrequency()};

#ifdef SE_ARCH_X86
  // The time stamp counter has to be measured.
  EXPECT_EQ(frequency, 0u);
#else
  // ARM64 counter (typically 1-1000 MHz) or the portable nanosecond clock.
  EXPECT_GT(frequency, 0u);
#endif
}

TEST(Arch, CpuRelaxIsCallable) {
  for (int i = 0; i < 1000; i++) SeCpuRelax();
  SUCCEED();
}

TEST(Arch, CpuidOnlyOnX86) {
  uint32_t regs[4] = {0xdeadbeef, 0xdeadbeef, 0xdeadbeef, 0xdeadbeef};
  const bool supported{SeCpuid(0, 0, regs)};

#ifdef SE_ARCH_X86
  ASSERT_TRUE(supported);

  // Leaf 0: EAX is the maximum supported leaf, which is at least 1 on any CPU
  // this code can run on.
  EXPECT_GE(regs[0], 1u);

  // The vendor id is EBX, EDX, ECX in that order: 12 printable characters.
  char vendor[13] = {};
  std::memcpy(vendor + 0, &regs[1], 4);
  std::memcpy(vendor + 4, &regs[3], 4);
  std::memcpy(vendor + 8, &regs[2], 4);
  EXPECT_GT(std::strlen(vendor), 0u);
  for (const char *c = vendor; *c; ++c) {
    EXPECT_GE(*c, ' ') << "vendor id has a non printable character";
  }
#else
  EXPECT_FALSE(supported);
  for (const uint32_t reg : regs) EXPECT_EQ(reg, 0u);
#endif
}

}  // namespace
