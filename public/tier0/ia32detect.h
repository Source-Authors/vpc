// Copyright Valve Corporation, All rights reserved.

#ifndef VPC_TIER0_IA32DETECT_H_
#define VPC_TIER0_IA32DETECT_H_

#include "tier0/arch.h"

// dimhotepus: Was x86-64 only asm with #error elsewhere (x86, ARM64).  The
// shared helper works everywhere; info stays zero without a CPUID instruction.
inline void cpuid(int *info, int function_id) noexcept {
  uint32_t regs[4];
  SeCpuid(static_cast<uint32_t>(function_id), 0, regs);
  for (int i = 0; i < 4; i++) info[i] = static_cast<int>(regs[i]);
}

// This section from http://iss.cs.cornell.edu/ia32.htm
typedef unsigned bit;

enum CPUVendor { INTEL, AMD, UNKNOWN_VENDOR };
class ia32detect {
 public:
  enum type_t { type_OEM, type_OverDrive, type_Dual, type_reserved };

  enum brand_t {
    brand_na,
    brand_Celeron,
    brand_PentiumIII,
    brand_PentiumIIIXeon,
    brand_reserved1,
    brand_reserved2,
    brand_PentiumIIIMobile,
    brand_reserved3,
    brand_Pentium4,
    brand_invalid
  };

#pragma pack(push, 1)

  struct version_t {
    bit Stepping : 4;
    bit Model : 4;
    bit Family : 4;
    bit Type : 2;
    bit Reserved1 : 2;
    bit XModel : 4;
    bit XFamily : 8;
    bit Reserved2 : 4;
  };

  struct misc_t {
    ::byte Brand;
    ::byte CLFLUSH;
    ::byte Reserved;
    ::byte APICId;
  };

  struct feature_t {
    bit FPU : 1;   // Floating Point Unit On-Chip
    bit VME : 1;   // Virtual 8086 Mode Enhancements
    bit DE : 1;    // Debugging Extensions
    bit PSE : 1;   // Page Size Extensions
    bit TSC : 1;   // Time Stamp Counter
    bit MSR : 1;   // Model Specific Registers
    bit PAE : 1;   // Physical Address Extension
    bit MCE : 1;   // Machine Check Exception
    bit CX8 : 1;   // CMPXCHG8 Instruction
    bit APIC : 1;  // APIC On-Chip
    bit Reserved1 : 1;
    bit SEP : 1;    // SYSENTER and SYSEXIT instructions
    bit MTRR : 1;   // Memory Type Range Registers
    bit PGE : 1;    // PTE Global Bit
    bit MCA : 1;    // Machine Check Architecture
    bit CMOV : 1;   // Conditional Move Instructions
    bit PAT : 1;    // Page Attribute Table
    bit PSE36 : 1;  // 32-bit Page Size Extension
    bit PSN : 1;    // Processor Serial Number
    bit CLFSH : 1;  // CLFLUSH Instruction
    bit Reserved2 : 1;
    bit DS : 1;    // Debug Store
    bit ACPI : 1;  // Thermal Monitor and Software Controlled Clock Facilities
    bit MMX : 1;   // Intel MMX Technology
    bit FXSR : 1;  // FXSAVE and FXRSTOR Instructions
    bit SSE : 1;   // Intel SSE Technology
    bit SSE2 : 1;  // Intel SSE2 Technology
    bit SS : 1;    // Self Snoop
    bit HTT : 1;   // Hyper Threading
    bit TM : 1;    // Thermal Monitor
    bit Reserved3 : 1;
    bit PBE : 1;  // Pending Brk. EN.
  };

#pragma pack(pop)

  tstring vendor_name;
  CPUVendor vendor;
  tstring brand;
  version_t version;
  misc_t misc;
  feature_t feature;
  ::byte *cache;

  ia32detect() {
    cache = nullptr;
    uint32 m = init0();

    uint32 *d = new uint32[m * 4];

    for (uint32 i = 1; i <= m; i++) {
      cpuid((int *)(d + (i - 1) * 4), i);
    }

    if (m >= 1) init1(d);

    if (m >= 2) init2(d[4] & 0xFF);

    delete[] d;

    // dimhotepus: init2 is not called when CPUID leaf 2 is missing (ARM64, old
    // CPUs), keep cache a valid empty, zero terminated list for readers.
    if (!cache) {
      cache = new ::byte[1];
      cache[0] = 0;
    }

    init0x80000000();

    //-----------------------------------------------------------------------
    // Get the vendor of the processor
    //-----------------------------------------------------------------------
    if (_tcscmp(vendor_name.c_str(), _T("GenuineIntel")) == 0) {
      vendor = INTEL;

    } else if (_tcscmp(vendor_name.c_str(), _T("AuthenticAMD")) == 0) {
      vendor = AMD;

    } else {
      vendor = UNKNOWN_VENDOR;
    }
  }

  // dimhotepus: cache was never freed.  Copies would free it twice, and
  // nobody copies (PME is a singleton), so forbid them.
  ~ia32detect() { delete[] cache; }

  ia32detect(const ia32detect &) = delete;
  ia32detect &operator=(const ia32detect &) = delete;

  const tstring version_text() const {
    tchar b[128];

    // dimhotepus: Bounded, sprintf is deprecated and unbounded.
    _sntprintf(b, sizeof(b) / sizeof(b[0]), _T("%u.%u.%u %s XVersion(%u.%u)"),
               version.Family,
              version.Model, version.Stepping, type_text(), version.XFamily,
              version.XModel);

    return tstring(b);
  }

 protected:
  const tchar *type_text() const {
    static const tchar *text[] = {_T("Intel OEM Processor"),
                                  _T("Intel OverDrive(R) Processor"),
                                  _T("Intel Dual Processor"), _T("reserved")};

    return text[version.Type];
  }

  const tstring brand_text() const {
    static const tchar *text[] = {_T("n/a"),
                                  _T("Celeron"),
                                  _T("Pentium III"),
                                  _T("Pentium III Xeon"),
                                  _T("reserved (4)"),
                                  _T("reserved (5)"),
                                  _T("Pentium III Mobile"),
                                  _T("reserved (7)"),
                                  _T("Pentium 4")};

    if (misc.Brand < brand_invalid)
      return tstring(text[misc.Brand]);
    else {
      tchar b[32];

      // dimhotepus: Bounded, sprintf is deprecated and unbounded.
      _sntprintf(b, sizeof(b) / sizeof(b[0]), _T("Brand %d (Update)"),
                 misc.Brand);

      return tstring(b);
    }
  }

 private:
  uint32 init0() {
    int data[4];
    char vendor_id[13];

    memset(vendor_id, 0, sizeof(vendor_id));
    cpuid(data, 0);

    memcpy(vendor_id + 0, &data[1], sizeof(data[1]));
    memcpy(vendor_id + 4, &data[3], sizeof(data[3]));
    memcpy(vendor_id + 8, &data[2], sizeof(data[2]));
    vendor_id[12] = '\0';

    uint32 m = data[0];
    vendor_name = vendor_id;

    return m;
  }

  void init1(uint32 *d) {
    version = *(version_t *)&d[0];
    misc = *(misc_t *)&d[1];
    feature = *(feature_t *)&d[3];
  }

  void process2(uint32 d, bool c[]) {
    if ((d & 0x80000000) == 0)
      for (int i = 0; i < 32; i += 8) c[(d >> i) & 0xFF] = true;
  }

  void init2(::byte count) {
    uint32 d[4];
    bool c[256];

    for (int ci1 = 0; ci1 < 256; ci1++) c[ci1] = false;

    for (int i = 0; i < count; i++) {
      cpuid((int *)d, 2);

      if (i == 0) d[0] &= 0xFFFFFF00;

      process2(d[0], c);
      process2(d[1], c);
      process2(d[2], c);
      process2(d[3], c);
    }

    // dimhotepus: Was a heap buffer overflow (ASan on Windows): the array had
    // exactly m descriptors, but cache[m] = 0 terminator was written after
    // them.  And descriptor 0 (means "no descriptor") was counted but never
    // stored.  Count the stored descriptors 1..255 only, plus the terminator.
    int m = 0;

    for (int ci2 = 1; ci2 < 256; ci2++)
      if (c[ci2]) m++;

    delete[] cache;
    cache = new ::byte[m + 1];

    m = 0;

    for (int ci3 = 1; ci3 < 256; ci3++)
      if (c[ci3]) cache[m++] = static_cast<::byte>(ci3);

    cache[m] = 0;
  }

  void init0x80000000() {
    uint32 m;

    int data[4];
    cpuid(data, 0x80000000);

    m = data[0];

    if ((m & 0x80000000) != 0) {
      uint32 *d = new uint32[(m - 0x80000000) * 4];

      for (uint32 i = 0x80000001; i <= m; i++) {
        cpuid((int *)(d + (i - 0x80000001) * 4), i);
      }

      // dimhotepus: The brand string is 48 bytes from leaves 0x80000002,
      // 0x80000003 and 0x80000004, d + 4 is leaf 0x80000002.  It was read when
      // only 0x80000002 existed (past the end of d), and it is not guaranteed
      // to be zero terminated.  Require all 3 leaves and terminate it.
      if (m >= 0x80000004) {
        char brand_string[3 * 4 * sizeof(uint32) + 1];
        memcpy(brand_string, d + 4, sizeof(brand_string) - 1);
        brand_string[sizeof(brand_string) - 1] = '\0';
        brand = (tchar *)brand_string;
      }

      // note the assignment to brand above does a copy, we need to delete
      delete[] d;
    }
  }
};

#endif  // VPC_TIER0_IA32DETECT_H_
