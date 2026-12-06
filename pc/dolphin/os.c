/* OS: memory arena, time, reports, "threads" and the other small services. */

#include "os_types.h"
#include "platform/pc.h"

#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define ARENA_SIZE 0x1800000
#define TIMER_CLOCK 40500000 /* ticks per second */
#undef abs                   /* a macro from the game's headers; __abs is defined here */

static char *arena_lo, *arena_hi;
static int int_level;
long __OSCurrHeap;
static ulong sound_mode = 1;

static void arena_init(void) {
  if (!arena_lo) {
    arena_lo = VirtualAlloc(NULL, ARENA_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!arena_lo) {
      pc_fatal("no memory");
    }
    arena_hi = arena_lo + ARENA_SIZE;
  }
}

void OSInit(void) {
  arena_init();
}

void *OSGetArenaLo(void) {
  arena_init();
  return arena_lo;
}

void *OSGetArenaHi(void) {
  arena_init();
  return arena_hi;
}

void OSSetArenaLo(void *p) {
  arena_lo = p;
}

void *OSAllocFromArenaLo(ulong size, ulong align) {
  char *p = (char *)(((ulong)arena_lo + align - 1) & ~(align - 1));

  arena_lo = (char *)(((ulong)p + size + align - 1) & ~(align - 1));
  if (arena_lo > arena_hi) {
    pc_fatal("arena is full");
  }
  return p;
}

/* Heaps: the C runtime's. */
void *OSInitAlloc(void *lo, void *hi, long max) {
  return lo;
}

void *OSAllocFromHeap(long heap, ulong size) {
  void *p = _aligned_malloc(size, 32);

  if (p) {
    memset(p, 0, size);
  }
  return p;
}

void OSFreeToHeap(long heap, void *p) {
  _aligned_free(p);
}

/* Bytes free; any healthy number will do. */
long OSCheckHeap(long heap) {
  return 0x400000;
}

/* Nothing interrupts the game: callbacks run inside pc_poll, which must not happen in a protected section. */
int pc_int_off(void) {
  return int_level > 0;
}

long OSDisableInterrupts(void) {
  return int_level++ == 0;
}

long OSRestoreInterrupts(long level) {
  long old = int_level == 0;

  if (int_level > 0) {
    int_level--;
  }
  if (int_level == 0) {
    pc_poll();
  }
  return old;
}

long long OSGetTime(void) {
  static LARGE_INTEGER freq, start;
  LARGE_INTEGER t;

  QueryPerformanceCounter(&t);
  if (!freq.QuadPart) {
    QueryPerformanceFrequency(&freq);
    start = t;
  }
  t.QuadPart -= start.QuadPart;
  return t.QuadPart / freq.QuadPart * TIMER_CLOCK + t.QuadPart % freq.QuadPart * TIMER_CLOCK / freq.QuadPart;
}

ulong OSGetTick(void) {
  return OSGetTime();
}

/* To the log, one line per report. */
void OSReport(const char *fmt, ...) {
  char line[256];
  va_list ap;
  size_t n;

  va_start(ap, fmt);
  vsnprintf(line, sizeof(line), fmt, ap);
  va_end(ap);
  n = strlen(line);
  while (n && line[n - 1] == '\n') {
    line[--n] = 0;
  }
  pc_log("%s", line);
}

void OSPanic(const char *file, long line, const char *fmt, ...) {
  char buf[512];
  va_list ap;

  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  pc_fatal("%s:%ld: %s", file, line, buf);
}

void __assert(char *file, long line, char *msg) {
  pc_fatal("%s:%ld: assertion failed: %s", file, line, msg);
}

ulong OSGetResetCode(void) {
  return 0;
}

long OSGetResetButtonState(void) {
  return 0;
}

long OSGetResetSwitchState(void) {
  return 0;
}

/* A reset starts the console again from the first title screen: here the program starts again. */
void OSResetSystem(long reset, ulong code, long force) {
  pc_log("OSResetSystem(%ld, %lx, %ld)", reset, code, force);
  if (!pc_start_again()) {
    pc_log("could not start again");
  }
  exit(0);
}

ulong OSGetSoundMode(void) {
  return sound_mode;
}

void OSSetSoundMode(ulong mode) {
  sound_mode = mode;
}

/* Caches */
void DCFlushRange(void *p, ulong n) {
  gx_tex_changed();
}

void DCFlushRangeNoSync(void *p, ulong n) {
  gx_tex_changed();
}

void DCStoreRange(void *p, ulong n) {
  gx_tex_changed();
}

/* Compiler intrinsics */
long __abs(long n) {
  return n < 0 ? -n : n;
}

double __fabs(double x) {
  return x < 0 ? -x : x;
}

double __frsqrte(double x) {
  return 1.0 / __builtin_sqrt(x);
}
