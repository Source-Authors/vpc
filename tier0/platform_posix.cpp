// Copyright Valve Corporation, All rights reserved.

#include "pch_tier0.h"
#include "tier0/platform.h"
#include "tier0/memalloc.h"
#include "tier0/dbg.h"
#include "tier0/threadtools.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <iterator>  // std::size
#include <mutex>

#include <sys/time.h>
#include <sys/utsname.h>
#include <unistd.h>

#ifdef OSX
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#endif

namespace {

// dimhotepus: Benchmark mode state was plain globals mutated by every time
// query (a data race under ThreadSanitizer).  Guard it with a mutex, it is only
// used for deterministic benchmark runs so contention does not matter.
std::mutex g_benchmark_mutex;
bool g_bBenchmarkMode = false;
double g_FakeBenchmarkTime = 0;
constexpr double g_FakeBenchmarkTimeInc = 1.0 / 66.0;

// Returns the next fake time if benchmark mode is on, otherwise a negative
// value.
double NextBenchmarkTime() {
  std::lock_guard<std::mutex> guard{g_benchmark_mutex};
  if (!g_bBenchmarkMode) return -1.0;

  g_FakeBenchmarkTime += g_FakeBenchmarkTimeInc;
  return g_FakeBenchmarkTime;
}

// dimhotepus: gettimeofday is wall clock time: it jumps when NTP or the user
// changes the clock, so "elapsed" time could go backwards.  The steady clock is
// monotonic.  The base is a function local static, so it is initialized once
// and thread safely (it used to be a racy `static int secbase`, which also
// overflows int after 2038).
struct ClockBase {
  ClockBase()
      : steady{std::chrono::steady_clock::now()},
        epoch_seconds{static_cast<uint64>(
            std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::system_clock::now().time_since_epoch())
                .count())} {}

  const std::chrono::steady_clock::time_point steady;
  const uint64 epoch_seconds;
};

const ClockBase &GetClockBase() {
  static const ClockBase base;
  return base;
}

}  // namespace

bool Plat_IsInBenchmarkMode() {
  std::lock_guard<std::mutex> guard{g_benchmark_mutex};
  return g_bBenchmarkMode;
}

void Plat_SetBenchmarkMode(bool bBenchmark) {
  std::lock_guard<std::mutex> guard{g_benchmark_mutex};
  g_bBenchmarkMode = bBenchmark;
}

uint64 Plat_GetClockStart() { return GetClockBase().epoch_seconds; }

double Plat_FloatTime() {
  if (const double fake{NextBenchmarkTime()}; fake >= 0.0) return fake;

  // dimhotepus: The first call used to return only the sub-second part of the
  // wall clock instead of 0 elapsed seconds.
  //
  // The time base must exist BEFORE the clock is read.  Writing
  // `now() - GetClockBase().steady` leaves the order of the operands
  // unspecified, and the first call creates the base: Clang read the clock
  // first, so the base was captured later than "now" and the first elapsed time
  // came out slightly negative (GCC happens to evaluate the other way).
  const ClockBase &base{GetClockBase()};
  const auto elapsed = std::chrono::steady_clock::now() - base.steady;
  return std::chrono::duration<double>(elapsed).count();
}

uint32 Plat_MSTime() {
  if (const double fake{NextBenchmarkTime()}; fake >= 0.0) {
    return static_cast<uint32>(fake * 1000.0);
  }

  // Base first, see Plat_FloatTime.
  const ClockBase &base{GetClockBase()};
  const auto elapsed = std::chrono::steady_clock::now() - base.steady;
  // Wraps around after ~49 days, as the return type implies.
  return static_cast<uint32>(
      std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
}

// Wraps the thread-safe versions of asctime. buf must be at least 26 bytes
char *Plat_asctime(const struct tm *tm, char *buf, size_t bufsize) {
  // dimhotepus: bufsize was ignored: asctime_r writes 26 bytes, a smaller
  // buffer was a buffer overflow.
  if (!tm || !buf || bufsize < 26) return nullptr;
  return asctime_r(tm, buf);
}

// Wraps the thread-safe versions of ctime. buf must be at least 26 bytes
char *Plat_ctime(const time_t *timep, char *buf, size_t bufsize) {
  // dimhotepus: Same as Plat_asctime, bufsize was ignored.
  if (!timep || !buf || bufsize < 26) return nullptr;
  return ctime_r(timep, buf);
}

// Wraps the thread-safe versions of gmtime
struct tm *Plat_gmtime(const time_t *timep, struct tm *result) {
  return gmtime_r(timep, result);
}

time_t Plat_timegm(struct tm *timeptr) { return timegm(timeptr); }

// Wraps the thread-safe versions of localtime
struct tm *Plat_localtime(const time_t *timep, struct tm *result) {
  return localtime_r(timep, result);
}

bool vtune(bool resume) { return false; }

// --------------------------------------------------------------------------
// Memory stuff.
// --------------------------------------------------------------------------

PLATFORM_INTERFACE void Plat_DefaultAllocErrorFn(unsigned long size) {}

typedef void (*Plat_AllocErrorFn)(unsigned long size);
Plat_AllocErrorFn g_AllocError = Plat_DefaultAllocErrorFn;

PLATFORM_INTERFACE void *Plat_Alloc(unsigned long size) {
  void *pRet = g_pMemAlloc()->Alloc(size);
  if (pRet) {
    return pRet;
  } else {
    g_AllocError(size);
    return 0;
  }
}

PLATFORM_INTERFACE void *Plat_Realloc(void *ptr, unsigned long size) {
  void *pRet = g_pMemAlloc()->Realloc(ptr, size);
  if (pRet) {
    return pRet;
  } else {
    g_AllocError(size);
    return 0;
  }
}

PLATFORM_INTERFACE void Plat_Free(void *ptr) {
#if !defined(STEAM) && !defined(NO_MALLOC_OVERRIDE)
  g_pMemAlloc()->Free(ptr);
#else
  free(ptr);
#endif
}

PLATFORM_INTERFACE void Plat_SetAllocErrorFn(Plat_AllocErrorFn fn) {
  g_AllocError = fn;
}

static char g_CmdLine[2048];

PLATFORM_INTERFACE void Plat_SetCommandLine(const char *cmdLine) {
  // dimhotepus: Do not crash on nullptr, treat it as an empty command line.
  if (!cmdLine) cmdLine = "";

  strncpy(g_CmdLine, cmdLine, sizeof(g_CmdLine));
  g_CmdLine[sizeof(g_CmdLine) - 1] = 0;
}

PLATFORM_INTERFACE void Plat_SetCommandLineArgs(char **argv, int argc) {
  g_CmdLine[0] = 0;

  // dimhotepus: Arguments were glued together without a separator
  // ("vpc/mksln" instead of "vpc /mksln"), so searching the command line for
  // an option (like -nowatchdog) could match across argument boundaries.
  for (int i = 0; i < argc; i++) {
    if (!argv[i]) continue;

    size_t used{strlen(g_CmdLine)};
    // Keep room for the separator and the terminator.
    if (used + 2 >= sizeof(g_CmdLine)) break;

    if (i > 0) g_CmdLine[used++] = ' ';
    strncpy(g_CmdLine + used, argv[i], sizeof(g_CmdLine) - used - 1);
    g_CmdLine[sizeof(g_CmdLine) - 1] = 0;
  }
}

PLATFORM_INTERFACE const tchar *Plat_GetCommandLine() { return g_CmdLine; }

PLATFORM_INTERFACE bool Is64BitOS() {
  // dimhotepus: Was `uname -m` through popen, which only knew x86_64 (false on
  // arm64 / aarch64) and spawned a shell.  A 64 bit process always runs on a
  // 64 bit OS, and uname() answers for 32 bit processes on a 64 bit kernel.
  if constexpr (sizeof(void *) == 8) return true;

  struct utsname info;
  if (uname(&info) != 0) return false;

  return strstr(info.machine, "64") != nullptr;
}

bool Plat_IsInDebugSession() {
#if defined(OSX)
  int mib[4];
  struct kinfo_proc info;
  size_t size;
  mib[0] = CTL_KERN;
  mib[1] = KERN_PROC;
  mib[2] = KERN_PROC_PID;
  mib[3] = getpid();
  size = sizeof(info);
  info.kp_proc.p_flag = 0;
  // dimhotepus: Do not trust the flags when the query failed.
  if (sysctl(mib, 4, &info, &size, NULL, 0) != 0) return false;
  return (info.kp_proc.p_flag & P_TRACED) == P_TRACED;
#elif defined(LINUX)
  // dimhotepus: Was "parent process command line starts with gdb": wrong for
  // lldb, strace, a debugger attached later, or a short pid file.  The kernel
  // reports who is tracing us directly.
  FILE *fp{fopen("/proc/self/status", "r")};
  if (!fp) return false;

  bool traced{false};
  char line[256];
  while (fgets(line, sizeof(line), fp) != nullptr) {
    constexpr char kTracerPid[] = "TracerPid:";
    if (strncmp(line, kTracerPid, sizeof(kTracerPid) - 1) == 0) {
      traced = atoi(line + sizeof(kTracerPid) - 1) != 0;
      break;
    }
  }

  fclose(fp);
  return traced;
#else
  // dimhotepus: Was a function without return statement here, undefined
  // behavior on other POSIX systems.
  return false;
#endif
}

void Plat_ExitProcess(int nCode) { _exit(nCode); }

static int s_nWatchDogTimerTimeScale = 0;
static bool s_bInittedWD = false;

static void InitWatchDogTimer(void) {
  if (!strstr(g_CmdLine, "-nowatchdog")) {
#ifdef _DEBUG
    s_nWatchDogTimerTimeScale = 10;  // debug is slow
#else
    s_nWatchDogTimerTimeScale = 1;
#endif
  }
}

// watchdog timer support
void BeginWatchdogTimer(int nSecs) {
  if (!s_bInittedWD) {
    s_bInittedWD = true;
    InitWatchDogTimer();
  }
  nSecs *= s_nWatchDogTimerTimeScale;
  nSecs = MIN(nSecs, 5 * 60);  // no more than 5 minutes no matter what
  if (nSecs > 0) alarm(nSecs);
}

void EndWatchdogTimer(void) { alarm(0); }

void Plat_GetLocalTime(struct tm *pNow) {
  // We just provide a wrapper on this function so we can protect access to
  // time() everywhere.
  time_t ltime;
  time(&ltime);

  Plat_ConvertToLocalTime(ltime, pNow);
}

void Plat_ConvertToLocalTime(uint64 nTime, struct tm *pNow) {
  // dimhotepus: localtime_r is thread safe, so the global mutex (and its
  // static initialization order hazard) is not needed anymore.
  const time_t ltime = (time_t)nTime;
  if (!localtime_r(&ltime, pNow)) memset(pNow, 0, sizeof(*pNow));
}

void Plat_GetTimeString(struct tm *pTime, char *pOut, int nMaxBytes) {
  // dimhotepus: nMaxBytes <= 0 wrote to pOut[-1].  asctime (global buffer) is
  // replaced by asctime_r, and the copy is bounded.
  if (!pOut || nMaxBytes <= 0) return;

  char buf[32];
  if (!pTime || !asctime_r(pTime, buf)) {
    pOut[0] = '\0';
    return;
  }

  strncpy(pOut, buf, nMaxBytes);
  pOut[nMaxBytes - 1] = '\0';
}

void Plat_gmtime(uint64 nTime, struct tm *pTime) {
  // dimhotepus: gmtime returns a shared buffer (data race) and nullptr on
  // failure, which the old code dereferenced.
  const time_t tmtTime = (time_t)nTime;
  if (!gmtime_r(&tmtTime, pTime)) memset(pTime, 0, sizeof(*pTime));
}

#ifdef LINUX
size_t ApproximateProcessMemoryUsage(void) {
  size_t nRet{0};

  FILE *pFile = fopen("/proc/self/statm", "r");
  if (pFile) {
    // dimhotepus: Values are in pages, they were read into int and multiplied
    // by a hard coded 4096: overflowed int above 2 GiB and was wrong on
    // systems with other page sizes (arm64 may use 16K or 64K).  fscanf
    // returns EOF (truthy) on failure, so check the exact count.
    unsigned long nSize{0}, nTotalProgramSize, nResident, nResidentSetSize,
        nShare, nSharedPagesTotal, nDummy0;
    if (fscanf(pFile, "%lu %lu %lu %lu %lu %lu %lu", &nSize,
               &nTotalProgramSize, &nResident, &nResidentSetSize, &nShare,
               &nSharedPagesTotal, &nDummy0) == 7) {
      const long page_size{sysconf(_SC_PAGESIZE)};
      nRet = static_cast<size_t>(nSize) *
             static_cast<size_t>(page_size > 0 ? page_size : 4096);
    }
    fclose(pFile);
  }
  return nRet;
}
#else

size_t ApproximateProcessMemoryUsage(void) { return 0; }

#endif
