// Copyright (c) 2024 The Source Authors.  All rights reserved.
//
// CPU architecture detection and small portable CPU primitives.
//
// Exactly one of the following is defined for a supported target:
//
//   SE_ARCH_X86_64  - x86-64 / AMD64 (also ARM64EC, which compiles as x64).
//   SE_ARCH_X86_32  - 32 bit x86.
//   SE_ARCH_ARM64   - AArch64 (Windows ARM64, Linux aarch64, Apple silicon).
//   SE_ARCH_ARM32   - 32 bit ARM.
//
// SE_ARCH_X86 is additionally defined for either x86 flavour.  When none of
// them is defined the code must use portable fallbacks.  Define
// SE_FORCE_PORTABLE_ARCH to force that, which is how the portable fallbacks
// are exercised on x86 CI machines.

#ifndef VPC_TIER0_ARCH_H_
#define VPC_TIER0_ARCH_H_

#include <stdint.h>

#include <chrono>

#if defined(SE_FORCE_PORTABLE_ARCH)
// Intentionally no architecture is selected.
#elif defined(__x86_64__) || defined(__amd64__) || defined(_M_X64) || \
    defined(_M_AMD64)
#define SE_ARCH_X86_64 1
#elif defined(__i386__) || defined(_M_IX86)
#define SE_ARCH_X86_32 1
#elif defined(__aarch64__) || defined(_M_ARM64)
#define SE_ARCH_ARM64 1
#elif defined(__arm__) || defined(_M_ARM)
#define SE_ARCH_ARM32 1
#endif

#if defined(SE_ARCH_X86_64) || defined(SE_ARCH_X86_32)
#define SE_ARCH_X86 1
#endif

// True MSVC (not clang-cl) lacks GNU inline asm, but has its own intrinsics.
#if defined(_MSC_VER) && !defined(__clang__)
#define SE_ARCH_TRUE_MSVC 1
#endif

#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(SE_ARCH_X86)
#include <cpuid.h>
#include <x86intrin.h>
#endif

//-----------------------------------------------------------------------------
// Debugger trap.
//-----------------------------------------------------------------------------
#if defined(_MSC_VER)
#define SE_DEBUGGER_BREAK() __debugbreak()
#elif defined(__has_builtin)
#if __has_builtin(__builtin_debugtrap)
#define SE_DEBUGGER_BREAK() __builtin_debugtrap()
#endif
#endif

#ifndef SE_DEBUGGER_BREAK
#if defined(SE_ARCH_X86)
#define SE_DEBUGGER_BREAK() __asm__ __volatile__("int3")
#elif defined(SE_ARCH_ARM64)
#define SE_DEBUGGER_BREAK() __asm__ __volatile__("brk #0xf000")
#else
#define SE_DEBUGGER_BREAK() __builtin_trap()
#endif
#endif

//-----------------------------------------------------------------------------
// Spin-wait hint.
//-----------------------------------------------------------------------------

/**
 * @brief Hints the CPU that the caller is in a spin-wait loop.
 */
inline void SeCpuRelax() noexcept {
#if defined(SE_ARCH_X86)
  _mm_pause();
#elif defined(SE_ARCH_ARM64) || defined(SE_ARCH_ARM32)
#if defined(SE_ARCH_TRUE_MSVC)
  __yield();
#else
  __asm__ __volatile__("yield" ::: "memory");
#endif
#else
  // Nothing portable to do.
#endif
}

//-----------------------------------------------------------------------------
// Cycle counter.
//-----------------------------------------------------------------------------

/**
 * @brief Reads the fastest monotonic per-CPU counter available.
 *
 * It is the time stamp counter on x86, the virtual counter on ARM64 and a
 * nanosecond steady clock elsewhere.  See SeCycleCounterFrequency() for the
 * rate it ticks at.
 */
inline uint64_t SeReadCycleCounter() noexcept {
#if defined(SE_ARCH_X86)
  return static_cast<uint64_t>(__rdtsc());
#elif defined(SE_ARCH_ARM64)
#if defined(SE_ARCH_TRUE_MSVC)
  // ARM encoding for CNTVCT_EL0
  constexpr auto SYS_CNTVCT_EL0 = ARM64_SYSREG(3, 3, 14, 0, 2);
  return static_cast<uint64_t>(_ReadStatusReg(SYS_CNTVCT_EL0));
#else
  uint64_t value;
  __asm__ __volatile__("isb\n\tmrs %0, cntvct_el0" : "=r"(value)::"memory");
  return value;
#endif
#else
  return static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
#endif
}

/**
 * @brief Tick rate of SeReadCycleCounter() in Hz if architecture defines it.
 * @return Ticks per second or 0 when it has to be measured (x86 TSC).
 */
inline uint64_t SeCycleCounterFrequency() noexcept {
#if defined(SE_ARCH_X86)
  return 0;
#elif defined(SE_ARCH_ARM64)
#if defined(SE_ARCH_TRUE_MSVC)
  // ARM encoding for CNTFREQ_EL0
  constexpr auto SYS_CNTFREQ_EL0 = ARM64_SYSREG(3, 3, 14, 0, 0);
  return static_cast<uint64_t>(_ReadStatusReg(SYS_CNTFREQ_EL0));
#else
  uint64_t value;
  __asm__ __volatile__("mrs %0, cntfrq_el0" : "=r"(value));
  return value;
#endif
#else
  return 1000000000ull;
#endif
}

//-----------------------------------------------------------------------------
// CPUID.
//-----------------------------------------------------------------------------

/**
 * @brief Executes CPUID.
 * @param leaf Function (EAX input).
 * @param subleaf Sub-function (ECX input).
 * @param regs Receives EAX, EBX, ECX, EDX in that order.
 * @return false when the architecture has no CPUID (regs are zeroed).
 */
inline bool SeCpuid(uint32_t leaf, uint32_t subleaf,
                    uint32_t (&regs)[4]) noexcept {
#if defined(SE_ARCH_X86)
#if defined(_MSC_VER)
  int info[4];
  __cpuidex(info, static_cast<int>(leaf), static_cast<int>(subleaf));
  for (int i = 0; i < 4; i++) regs[i] = static_cast<uint32_t>(info[i]);
#else
  // __cpuid_count preserves EBX correctly for 32 bit position independent
  // code, which hand written asm does not.
  __cpuid_count(leaf, subleaf, regs[0], regs[1], regs[2], regs[3]);
#endif
  return true;
#else
  (void)leaf;
  (void)subleaf;
  regs[0] = regs[1] = regs[2] = regs[3] = 0;
  return false;
#endif
}

#endif  // !VPC_TIER0_ARCH_H_
