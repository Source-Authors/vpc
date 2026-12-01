// Copyright Valve Corporation, All rights reserved.

#include "pch_tier0.h"

#if defined(_WIN32) && !defined(_X360)
#include "winlite.h"
#include "cputopology.h"
#elif defined(PLATFORM_OSX)
#include <sys/sysctl.h>
#endif

#if defined(POSIX)
#include <unistd.h>
#endif

#ifndef _PS3
#include "tier0_strtools.h"
#endif

#ifdef PLATFORM_WINDOWS_PC
#include <intrin.h>
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

const tchar* GetProcessorVendorId();

// dimhotepus: Was x86-64-only asm (#error on x86 and ARM64) that also never set
// ECX, so leaf 4 (cache topology) read an undefined sub-leaf.  Returns false
// when the CPU architecture has no CPUID instruction.
static bool cpuid(uint32 function, uint32& out_eax, uint32& out_ebx,
                  uint32& out_ecx, uint32& out_edx, uint32 subleaf = 0) {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  uint32 regs[4];
  if (!SeCpuid(function, subleaf, regs)) return false;

  out_eax = regs[0];
  out_ebx = regs[1];
  out_ecx = regs[2];
  out_edx = regs[3];

  return true;
#endif
}

static bool CheckMMXTechnology() {
#if defined(_X360) || defined(_PS3)
  return true;
#else
  uint32 eax, ebx, edx, unused;
  if (!cpuid(1, eax, ebx, unused, edx)) return false;

  return (edx & 0x800000) != 0;
#endif
}

static bool CheckSSETechnology() {
#if defined(_X360) || defined(_PS3)
  return true;
#else
  // Win98 is not supported, so just check SSE support.
  uint32 eax, ebx, edx, unused;
  if (!cpuid(1, eax, ebx, unused, edx)) {
    return false;
  }

  return (edx & 0x2000000L) != 0;
#endif
}

static bool CheckSSE2Technology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  uint32 eax, ebx, edx, unused;
  if (!cpuid(1, eax, ebx, unused, edx)) return false;

  return (edx & 0x04000000) != 0;
#endif
}

bool CheckSSE3Technology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  uint32 eax, ebx, edx, ecx;
  if (!cpuid(1, eax, ebx, ecx, edx)) return false;

  return (ecx & 0x00000001) != 0;  // bit 1 of ECX
#endif
}

bool CheckSSSE3Technology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  // SSSE 3 is implemented by both Intel and AMD
  // detection is done the same way for both vendors
  uint32 eax, ebx, edx, ecx;
  if (!cpuid(1, eax, ebx, ecx, edx)) return false;

  return (ecx & (1 << 9)) != 0;  // bit 9 of ECX
#endif
}

bool CheckSSE41Technology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  // SSE 4.1 is implemented by both Intel and AMD
  // detection is done the same way for both vendors
  uint32 eax, ebx, edx, ecx;
  if (!cpuid(1, eax, ebx, ecx, edx)) return false;

  return (ecx & (1 << 19)) != 0;  // bit 19 of ECX
#endif
}

bool CheckSSE42Technology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  // SSE 4.2 is implemented by both Intel and AMD
  // detection is done the same way for both vendors
  uint32 eax, ebx, edx, ecx;
  if (!cpuid(1, eax, ebx, ecx, edx)) return false;

  return (ecx & (1 << 20)) != 0;  // bit 20 of ECX
#endif
}

bool CheckSSE4aTechnology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  // SSE 4a is an AMD-only feature
  const char* pchVendor = GetProcessorVendorId();
  if (0 != V_tier0_stricmp(pchVendor, "AuthenticAMD")) return false;

  uint32 eax, ebx, edx, ecx;
  if (!cpuid(0x80000001, eax, ebx, ecx, edx)) return false;

  return (ecx & (1 << 6)) != 0;  // bit 6 of ECX
#endif
}

static bool Check3DNowTechnology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  uint32 eax, unused;
  if (!cpuid(0x80000000, eax, unused, unused, unused)) return false;

  if (eax > 0x80000000L) {
    if (!cpuid(0x80000001, unused, unused, unused, eax)) return false;

    return (eax & 1 << 31) != 0;
  }
  return false;
#endif
}

static bool CheckCMOVTechnology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  uint32 eax, ebx, edx, unused;
  if (!cpuid(1, eax, ebx, unused, edx)) return false;

  return (edx & (1 << 15)) != 0;
#endif
}

static bool CheckFCMOVTechnology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  uint32 eax, ebx, edx, unused;
  if (!cpuid(1, eax, ebx, unused, edx)) return false;

  return (edx & (1 << 16)) != 0;
#endif
}

static bool CheckRDTSCTechnology() {
#if defined(_X360) || defined(_PS3)
  return false;
#else
  uint32 eax, ebx, edx, unused;
  if (!cpuid(1, eax, ebx, unused, edx)) return false;

  return (edx & 0x10) != 0;
#endif
}

// Return the Processor's vendor identification string, or "Generic_x86" if it
// doesn't exist on this CPU
namespace {

// dimhotepus: The vendor id used to be a function-level static buffer that was
// memset on each call: a data race when called from several threads.
struct VendorString {
  VendorString() {
    memset(value, 0, sizeof(value));

    uint32 unused, regs[3];
    if (!cpuid(0, unused, regs[0], regs[2], regs[1])) {
#if defined(SE_ARCH_ARM64) || defined(SE_ARCH_ARM32)
      _tcscpy(value, _T( "ARM" ));
#else
      _tcscpy(value, _T( "Generic_x86" ));
#endif
    } else {
      memcpy(value + 0, &(regs[0]), sizeof(regs[0]));
      memcpy(value + 4, &(regs[1]), sizeof(regs[1]));
      memcpy(value + 8, &(regs[2]), sizeof(regs[2]));
    }
  }

  tchar value[13];
};

}  // namespace

const tchar* GetProcessorVendorId() {
#if defined(_X360) || defined(_PS3)
  return "PPC";
#else
  // Initialized once, thread safe.
  static const VendorString vendor;
  return vendor.value;
#endif
}

// See Intel?64 and IA-32 Architectures Developer's Manual: Vol. 2A
// https://www.intel.com/content/www/us/en/architecture-and-technology/64-ia-32-architectures-software-developer-vol-2a-manual.html
int LogicalProcessorsPerCore() {
#if defined(_X360) || defined(_PS3) || defined(LINUX)
  return 2;  //
#elif defined(_WIN32)
  uint32 nMaxStandardFnSupported, nVendorId[3];
  if (!cpuid(0, nMaxStandardFnSupported, nVendorId[0], nVendorId[2],
             nVendorId[1])) {
    return 1;
  }

  uint32 nFn1_Eax, nFn1_Ebx, nFn1_Ecx, nFn1_Edx;
  if (!cpuid(1, nFn1_Eax, nFn1_Ebx, nFn1_Ecx, nFn1_Edx)) {
    return 1;
  }

  enum CpuidFnMasks {
    HTT = 0x10000000,                    // Fn0000_0001  EDX[28]
    LogicalProcessorCount = 0x00FF0000,  // Fn0000_0001  EBX[23:16]
    ApicId = 0xFF000000,                 // Fn0000_0001  EBX[31:24]
    NC_Intel = 0xFC000000,               // Fn0000_0004  EAX[31:26]
    NC_Amd = 0x000000FF,                 // Fn8000_0008  ECX[7:0]
    CmpLegacy_Amd = 0x00000002,          // Fn8000_0001  ECX[1]
    ApicIdCoreIdSize_Amd = 0x0000F000    // Fn8000_0008  ECX[15:12]
  };

  // Determine if hardware threading is enabled.
  if (nFn1_Edx & HTT) {
    // Determine the total number of logical processors per package.
    int nLogProcsPerPkg = (nFn1_Ebx & LogicalProcessorCount) >> 16;
    int nCoresPerPkg = 1;

    if (((nFn1_Ebx >> 16) & 0xFF) <=
        1)  // Has Hyper-Threading OR Core Multi-Processing not been enabled ?
    {
      // NOTE:  This is only tested on Intel CPUs; I don't know if it's true on
      // AMD, as I have no HT AMD to test on
      return 1;  // HT was turned off, for all intents and purposes in our
                 // engine it means one logical CPU per core
    }

    // Determine the total number of cores per package.  This info
    // is extracted differently dependending on the cpu vendor.
    if (nVendorId[0] == 'uneG' && nVendorId[1] == 'Ieni' &&
        nVendorId[2] == 'letn')  // GenuineIntel
    {
      if (nMaxStandardFnSupported >= 4) {
        uint32 nFn4_Eax, nFn4_Ebx, nFn4_Ecx, nFn4_Edx;
        if (cpuid(4, nFn4_Eax, nFn4_Ebx, nFn4_Ecx, nFn4_Edx)) {
          nCoresPerPkg = ((nFn4_Eax & NC_Intel) >> 26) + 1;
        }
      }
      // <Sergiy> as the DirectX CoreDetection sample goes, the logic is that on
      // old processors where the functions aren't supported, we assume one core
      // per package, multiple logical processors per package I suspect this may
      // be wrong, especially for AMD processors.
      return nLogProcsPerPkg / nCoresPerPkg;
    }
#if 0  // <Sergiy> To make as concervative change as possible now, I'll skip AMD
       // hyperthread detection	
		else
		{
			if( nVendorId[0] == 'htuA' && nVendorId[1] == 'itne' && nVendorId[2] == 'DMAc' ) // AuthenticAMD
			{
				uint32 nFnx8_Eax, nFnx8_Ebx, nFnx8_Ecx, nFnx8_Edx ;
				if( cpuid( 0x80000008, nFnx8_Eax, nFnx8_Ebx, nFnx8_Ecx, nFnx8_Edx ) )
				{
					// AMD reports the msb width of the CORE_ID bit field of the APIC ID
					// in ApicIdCoreIdSize_Amd.  The maximum value represented by the msb
					// width is the theoretical number of cores the processor can support
					// and not the actual number of current cores, which is how the msb width
					// of the CORE_ID bit field has been traditionally determined.  If the
					// ApicIdCoreIdSize_Amd value is zero, then you use the traditional method
					// to determine the CORE_ID msb width.
					DWORD msbWidth = nFnx8_Ecx & ApicIdCoreIdSize_Amd;
					if( msbWidth )
					{
						// Set nCoresPerPkg to the maximum theortical number of cores
						// the processor package can support (2 ^ width) so the APIC
						// extractor object can be configured to extract the proper
						// values from an APIC.
						nCoresPerPkg = 1 << ( msbWidth >> 12 );
					}
					else
					{
						// Set nCoresPerPkg to the actual number of cores being reported
						// by the CPUID instruction.
						nCoresPerPkg = ( nFnx8_Ecx & NC_Amd ) + 1;
					}
				}
			}
			// <Sergiy> as the DirectX CoreDetection sample goes, the logic is that on old processors where
			// the functions aren't supported, we assume one core per package, multiple logical processors per package
			// I suspect this may be wrong, especially for AMD processors. 
			return nLogProcsPerPkg / nCoresPerPkg; 
		}
#endif
  }
  return 1;
#endif
}

// Measure the processor clock speed by sampling the cycle count, waiting
// for some fraction of a second, then measuring the elapsed number of cycles.
static int64 CalculateClockSpeed() {
#if defined(_X360) || defined(_PS3)
  // Xbox360 and PS3 have the same clock speed and share a lot of
  // characteristics on PPU
  return 3200000000LL;
#else
#if defined(_WIN32)
  LARGE_INTEGER waitTime, startCount, curCount;
  CCycleCount start, end;

  // Take 1/32 of a second for the measurement.
  QueryPerformanceFrequency(&waitTime);
  int scale = 5;
  waitTime.QuadPart >>= scale;

  QueryPerformanceCounter(&startCount);
  start.Sample();
  do {
    QueryPerformanceCounter(&curCount);
  } while (curCount.QuadPart - startCount.QuadPart < waitTime.QuadPart);
  end.Sample();

  return (end.m_Int64 - start.m_Int64) << scale;
#elif defined(POSIX)
  extern uint64 CalculateCPUFreq();  // from cpu_posix.cpp
  // dimhotepus: Was Error("Unable to determine CPU Frequency"), which aborted
  // the process on arm64, Apple silicon and many VMs / containers where the
  // frequency is not reported.  Never zero: it is a divisor.
  return static_cast<int64>(CalculateCPUFreq());
#else
#error "Please implement Clock Speed function for this platform"
#endif
#endif
}

static void FillCPUInformation(CPUInformation& pi) {
  pi.m_Size = 0;
  pi.m_bRDTSC = 0;
  pi.m_bCMOV = 0; 
  pi.m_bFCMOV = 0;
  pi.m_bSSE = 0;
  pi.m_bSSE2 = 0;
  pi.m_b3DNow = 0;
  pi.m_bMMX = 0;
  pi.m_bHT = 0;
  pi.m_nLogicalProcessors = 0;
  pi.m_nPhysicalProcessors = 0;
  pi.m_bSSE3 = 0;
  pi.m_bSSSE3 = 0;
  pi.m_bSSE4a = 0;
  pi.m_bSSE41 = 0;
  pi.m_bSSE42 = 0;
  pi.m_Speed = 0;
  pi.m_szProcessorID = nullptr;

  // Fill out the structure, and return it:
  pi.m_Size = sizeof(pi);
  // Grab the processor frequency:
  pi.m_Speed = CalculateClockSpeed();

  // Get the logical and physical processor counts:

#if defined(_X360)
  pi.m_nPhysicalProcessors = 3;
  pi.m_nLogicalProcessors = 6;
#elif defined(_PS3)
  pi.m_nPhysicalProcessors = 1;
  pi.m_nLogicalProcessors = 2;
#elif defined(_WIN32) && !defined(_X360)
  SYSTEM_INFO si = {};
  GetNativeSystemInfo(&si);

  pi.m_nLogicalProcessors =
      static_cast<uint8>(clamp(si.dwNumberOfProcessors, 1U, 255U));

  CpuTopology topo;
  pi.m_nPhysicalProcessors =
      static_cast<uint8>(clamp(topo.NumberOfSystemCores(), 1U, 255U));

  // Make sure I always report at least one, when running WinXP with the /ONECPU
  // switch, it likes to report 0 processors for some reason.
  if (pi.m_nPhysicalProcessors == 0 && pi.m_nLogicalProcessors == 0) {
    Assert( !"Sergiy: apparently I didn't fix some CPU detection code completely. Let me know and I'll do my best to fix it soon." );
    pi.m_nPhysicalProcessors = 1;
    pi.m_nLogicalProcessors = 1;
  }
#elif defined(LINUX)
  pi.m_nLogicalProcessors = 0;
  pi.m_nPhysicalProcessors = 0;
  // dimhotepus: Prefer the OS count: counting "processor" lines of
  // /proc/cpuinfo is wrong inside containers and on some architectures.
  const long online{sysconf(_SC_NPROCESSORS_ONLN)};
  if (online > 0) {
    pi.m_nLogicalProcessors = static_cast<uint8>(MIN(online, 255L));
  }
  const int k_cMaxProcessors = 256;
  bool rgbProcessors[k_cMaxProcessors];
  memset(rgbProcessors, 0, sizeof(rgbProcessors));
  int cMaxCoreId = 0;

  FILE* fpCpuInfo = fopen("/proc/cpuinfo", "r");
  if (fpCpuInfo) {
    char rgchLine[256];
    while (fgets(rgchLine, sizeof(rgchLine), fpCpuInfo)) {
      // dimhotepus: strchr may return nullptr for a line without ':' (or a
      // line cut by the buffer size), the old code dereferenced nullptr + 1.
      char* pchValue = strchr(rgchLine, ':');

      // Only count lines when the OS could not tell us.
      if (online <= 0 && pchValue &&
          !strncasecmp(rgchLine, "processor", strlen("processor")) &&
          pi.m_nLogicalProcessors < 255) {
        pi.m_nLogicalProcessors++;
      }
      if (pchValue && !strncasecmp(rgchLine, "core id", strlen("core id"))) {
        cMaxCoreId = MAX(cMaxCoreId, atoi(pchValue + 1));
      }
      if (pchValue &&
          !strncasecmp(rgchLine, "physical id", strlen("physical id"))) {
        // it seems (based on survey data) that we can see
        // processor N (N > 0) when it's the only processor in
        // the system.  so keep track of each processor
        int cPhysicalId = atoi(pchValue + 1);
        if (cPhysicalId >= 0 && cPhysicalId < k_cMaxProcessors) {
          rgbProcessors[cPhysicalId] = true;
        }
      }
    }
    fclose(fpCpuInfo);
    for (int i = 0; i < k_cMaxProcessors; i++)
      if (rgbProcessors[i]) pi.m_nPhysicalProcessors++;
    pi.m_nPhysicalProcessors *= (cMaxCoreId + 1);
  } else {
    // dimhotepus: Not fatal, /proc may be unavailable in sandboxes.
    pi.m_nPhysicalProcessors = 0;
  }

  // dimhotepus: arm64, VMs and containers have no "physical id" / "core id"
  // lines, so the count was 0 and m_bHT was wrongly reported as true.
  if (pi.m_nLogicalProcessors == 0) pi.m_nLogicalProcessors = 1;
  if (pi.m_nPhysicalProcessors == 0 ||
      pi.m_nPhysicalProcessors > pi.m_nLogicalProcessors) {
    pi.m_nPhysicalProcessors = pi.m_nLogicalProcessors;
  }

#elif defined(OSX)
  // dimhotepus: Report real physical / logical counts (SMT, and performance
  // vs efficiency cores on Apple silicon) instead of HW_NCPU for both.
  int logical{1}, physical{1};
  size_t len{sizeof(logical)};
  if (sysctlbyname("hw.logicalcpu", &logical, &len, nullptr, 0) != 0 ||
      logical < 1) {
    logical = 1;
  }
  len = sizeof(physical);
  if (sysctlbyname("hw.physicalcpu", &physical, &len, nullptr, 0) != 0 ||
      physical < 1) {
    physical = logical;
  }
  pi.m_nLogicalProcessors = static_cast<uint8>(MIN(logical, 255));
  pi.m_nPhysicalProcessors = static_cast<uint8>(MIN(physical, 255));
#endif

  // Determine Processor Features:
  pi.m_bRDTSC = CheckRDTSCTechnology();
  pi.m_bCMOV = CheckCMOVTechnology();
  pi.m_bFCMOV = CheckFCMOVTechnology();
  pi.m_bMMX = CheckMMXTechnology();
  pi.m_bSSE = CheckSSETechnology();
  pi.m_bSSE2 = CheckSSE2Technology();
  pi.m_bSSE3 = CheckSSE3Technology();
  pi.m_bSSSE3 = CheckSSSE3Technology();
  pi.m_bSSE4a = CheckSSE4aTechnology();
  pi.m_bSSE41 = CheckSSE41Technology();
  pi.m_bSSE42 = CheckSSE42Technology();
  pi.m_b3DNow = Check3DNowTechnology();
  pi.m_szProcessorID = (tchar*)GetProcessorVendorId();
  pi.m_bHT = pi.m_nPhysicalProcessors < pi.m_nLogicalProcessors;
}

const CPUInformation& GetCPUInformation() {
  // dimhotepus: Was a global filled lazily with m_Size as the "initialized"
  // flag: a data race when two threads asked at once, and a static
  // initialization order hazard (the global's constructor could run after
  // fasttimer.cpp's CClockSpeedInit already filled it in).  A function local
  // static is initialized exactly once, thread safely.
  static const CPUInformation& info = [] () -> const CPUInformation& {
    static CPUInformation pi;
    FillCPUInformation(pi);
    return pi;
  }();
  return info;
}
