
// Copyright Valve Corporation, All rights reserved.
//
// Purpose: Defines the type fltx4 + avoids cyclic includion.

#ifndef VPC_MATHLIB_FLTX4_H_
#define VPC_MATHLIB_FLTX4_H_

#include <cstdint>

#include "tier0/arch.h"

// dimhotepus: Was a hard coded `#define USE_STDC_FOR_SIMD 0`, which made every
// target use SSE's __m128: ARM64 (no <xmmintrin.h>) failed to compile all of
// mathlib.  Use SIMD types only where they exist.
#ifndef USE_STDC_FOR_SIMD
#if defined(SE_ARCH_X86) || defined(PLATFORM_PPC) || defined(_PS3) || \
    defined(_X360)
#define USE_STDC_FOR_SIMD 0
#else
#define USE_STDC_FOR_SIMD 1
#endif
#endif

#if (!defined(PLATFORM_PPC) && (USE_STDC_FOR_SIMD == 0))
#define _SSE1 1
#endif

#if defined(SE_ARCH_X86) && (USE_STDC_FOR_SIMD == 0)
#include <xmmintrin.h>
#endif

// I thought about defining a class/union for the SIMD packed floats instead of
// using fltx4, but decided against it because (a) the nature of SIMD code which
// includes comparisons is to blur the relationship between packed floats and
// packed integer types and (b) not sure that the compiler would handle
// generating good code for the intrinsics.

#if USE_STDC_FOR_SIMD

// dimhotepus: Portable stand-in for __m128 (16 byte aligned, 4 floats).
union alignas(16) fltx4 {
  float m128_f32[4];
  std::uint32_t m128_u32[4];
};

typedef fltx4 i32x4;
typedef fltx4 u32x4;

#ifdef _PS3
typedef fltx4 u32x4;
typedef fltx4 i32x4;
#endif
typedef fltx4 bi32x4;

#elif (defined(_PS3))

union fltx4_union {
  // This union allows float/int access (which generally shouldn't be done in
  // inner loops)

  vec_float4 vmxf;
  vec_int4 vmxi;
  vec_uint4 vmxui;
  __vector bool vmxbi;

  struct {
    float x;
    float y;
    float z;
    float w;
  };

  float m128_f32[4];
  uint32 m128_u32[4];
  int32 m128_i32[4];
};

typedef vec_float4 fltx4;
typedef vec_uint4 u32x4;
typedef vec_int4 i32x4;
typedef __vector bool bi32x4;

#define DIFFERENT_NATIVE_VECTOR_TYPES  // true if the compiler has different
                                       // types for float4, uint4, int4, etc

#elif (defined(_X360))

union fltx4_union {
  // This union allows float/int access (which generally shouldn't be done in
  // inner loops)
  __vector4 vmx;
  float m128_f32[4];
  uint32 m128_u32[4];
};

typedef __vector4 fltx4;
typedef __vector4 i32x4;  // a VMX register; just a way of making it explicit
                          // that we're doing integer ops.
typedef __vector4 u32x4;  // a VMX register; just a way of making it explicit
                          // that we're doing unsigned integer ops.
typedef fltx4 bi32x4;
#else

using fltx4 = __m128;
using i32x4 = __m128;
using u32x4 = __m128;
using bi32x4 = fltx4;

#endif

#endif  // VPC_MATHLIB_FLTX4_H_
