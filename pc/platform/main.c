/* Start of the program: options, then main.dol's main. */

#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

void Dol_main(void);

const char *pc_iso_path;
int pc_fast;
int pc_no_movies;

/* One log per run in logs\ of the user's application data, written as it goes so that it survives a crash. The run
   writes latest.log; at the next start it is renamed by when that run started (biotofu-YYYYMMDD-HHMMSS.log). No run's
   log is overwritten; past the last KEEP_LOGS, the oldest are deleted. Not with --fast. */
#define LOG_MAX (4 << 20) /* bytes; a log that keeps growing stops there */
#define KEEP_LOGS 20

static FILE *log_file;
static char log_path[MAX_PATH + 64], log_dir[MAX_PATH];

static int by_name(const void *a, const void *b) {
  return strcmp(*(char *const *)a, *(char *const *)b);
}

/* Deletes the oldest logs of dir beyond KEEP_LOGS. Their names sort by time. */
static void prune_logs(const char *dir) {
  char pattern[MAX_PATH], path[MAX_PATH], *names[256];
  WIN32_FIND_DATAA f;
  HANDLE h;
  int n = 0, i;

  snprintf(pattern, sizeof(pattern), "%sbiotofu-*.log", dir);
  h = FindFirstFileA(pattern, &f);
  if (h == INVALID_HANDLE_VALUE) {
    return;
  }
  do {
    if (n < (int)SDL_arraysize(names)) {
      names[n++] = SDL_strdup(f.cFileName);
    }
  } while (FindNextFileA(h, &f));
  FindClose(h);
  qsort(names, n, sizeof(names[0]), by_name);
  for (i = 0; i < n; i++) {
    if (i < n - KEEP_LOGS) {
      snprintf(path, sizeof(path), "%s%s", dir, names[i]);
      DeleteFileA(path);
    }
    SDL_free(names[i]);
  }
}

/* Gives the last run's latest.log the name of when that run started, from the time on its first line. Returns 0 if
   it is still there: another BioTofu is running and writing it. */
static int keep_latest(const char *latest) {
  char line[64] = "", path[MAX_PATH + 64], stamp[32], again[8] = "";
  unsigned y, mo, d, h, mi, s;
  FILE *f = fopen(latest, "r");
  int i;

  if (!f) {
    return 1; /* none */
  }
  if (!fgets(line, sizeof(line), f) || sscanf(line, "%4u-%2u-%2u %2u:%2u:%2u", &y, &mo, &d, &h, &mi, &s) != 6) {
    y = mo = d = h = mi = s = 0;
  }
  fclose(f);
  snprintf(stamp, sizeof(stamp), "%04u%02u%02u-%02u%02u%02u", y, mo, d, h, mi, s);
  for (i = 1; i < 10; i++) {
    if (i > 1) { /* a run in the same second: -2, -3 and on */
      snprintf(again, sizeof(again), "-%d", i);
    }
    snprintf(path, sizeof(path), "%sbiotofu-%s%s.log", log_dir, stamp, again);
    if (MoveFileA(latest, path)) {
      return 1;
    }
    if (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS) {
      return 0;
    }
  }
  return 0;
}

static void open_log(void) {
  char *pref = pc_pref_path();
  SYSTEMTIME t;

  if (!pref) {
    return;
  }
  snprintf(log_dir, sizeof(log_dir), "%slogs\\", pref);
  SDL_free(pref);
  CreateDirectoryA(log_dir, NULL);
  snprintf(log_path, sizeof(log_path), "%slatest.log", log_dir);
  if (!keep_latest(log_path)) { /* this run gets a name of its own */
    GetLocalTime(&t);
    snprintf(log_path, sizeof(log_path), "%sbiotofu-%04u%02u%02u-%02u%02u%02u-%lu.log", log_dir, t.wYear, t.wMonth,
             t.wDay, t.wHour, t.wMinute, t.wSecond, GetCurrentProcessId());
  }
  log_file = fopen(log_path, "w");
  prune_logs(log_dir);
}

/* Opens the logs folder in Explorer, with this run's log selected. */
void pc_show_log(void) {
  char args[MAX_PATH + 80];

  if (log_file) {
    snprintf(args, sizeof(args), "/select,\"%s\"", log_path);
    ShellExecuteA(NULL, NULL, "explorer.exe", args, NULL, SW_SHOWNORMAL);
  } else if (log_dir[0]) {
    ShellExecuteA(NULL, "open", log_dir, NULL, NULL, SW_SHOWNORMAL);
  }
}


static void print_line(const char *fmt, va_list ap) {
  va_list again;

  va_copy(again, ap);
  fflush(stdout);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  fflush(stderr);
  if (log_file && ftell(log_file) < LOG_MAX) {
    SYSTEMTIME t;

    GetLocalTime(&t);
    fprintf(log_file, "%04u-%02u-%02u %02u:%02u:%02u.%03u  retrace %u  ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
            t.wSecond, t.wMilliseconds, pc_retrace);
    vfprintf(log_file, fmt, again);
    fputc('\n', log_file);
    if (ftell(log_file) >= LOG_MAX) {
      fputs("The log is full; nothing more is written to it.\n", log_file);
    }
    fflush(log_file);
  }
  va_end(again);
}

/* Says why the program stops, unless it runs unattended (--fast). */
static void tell_stop(const char *what) {
  char msg[1024];

  if (pc_fast) {
    return;
  }
  if (!log_file) {
    snprintf(msg, sizeof(msg), "BioTofu has to stop: %s", what);
    MessageBoxA(NULL, msg, "BioTofu", MB_OK | MB_ICONERROR);
    return;
  }
  snprintf(msg, sizeof(msg), "BioTofu has to stop: %s\n\nThe details are in %s\n\nShow the log in its folder?", what,
           log_path);
  if (MessageBoxA(NULL, msg, "BioTofu", MB_YESNO | MB_ICONERROR) == IDYES) {
    pc_show_log();
  }
}

void pc_log(const char *fmt, ...) {
  va_list ap;

  va_start(ap, fmt);
  print_line(fmt, ap);
  va_end(ap);
}

void pc_fatal(const char *fmt, ...) {
  char msg[512];
  va_list ap;

  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  pc_log("%s", msg);
  tell_stop(msg);
  exit(3);
}

void pc_stub(const char *name) {
  pc_fatal("not implemented: %s (called from %p)", name, __builtin_return_address(0));
}

/* An address as module+offset: the offset added to the module's ImageBase is what addr2line takes. */
static HMODULE module_of(const void *a) {
  HMODULE m;

  if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, a, &m)) {
    return NULL;
  }
  return m;
}

static void where(const void *a, char *buf, size_t size) {
  HMODULE m = module_of(a);
  char path[MAX_PATH];
  const char *name;

  if (m && GetModuleFileNameA(m, path, sizeof(path))) {
    name = strrchr(path, '\\');
    snprintf(buf, size, "%p (%s+%lx)", a, name ? name + 1 : path, (unsigned long)((const char *)a - (const char *)m));
  } else {
    snprintf(buf, size, "%p", a);
  }
}

/* The name of the function an address is in, from the symbol table at the end of the module's file: the exe and both
   modules keep theirs. The offset from the function's start goes to *off. */
static int symbol_of(const void *a, char *name, size_t size, unsigned long *off) {
  HMODULE m = module_of(a);
  IMAGE_NT_HEADERS *nt;
  IMAGE_SECTION_HEADER *sec;
  IMAGE_SYMBOL *syms = NULL, *best = NULL;
  char path[MAX_PATH], *strs = NULL;
  DWORD rva, n, i, got, best_rva = 0, strs_size = 0;
  HANDLE f;

  if (!m || !GetModuleFileNameA(m, path, sizeof(path))) {
    return 0;
  }
  nt = (IMAGE_NT_HEADERS *)((char *)m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
  sec = IMAGE_FIRST_SECTION(nt);
  n = nt->FileHeader.NumberOfSymbols;
  rva = (DWORD)((const char *)a - (const char *)m);
  if (!nt->FileHeader.PointerToSymbolTable || !n) {
    return 0;
  }
  f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
  if (f == INVALID_HANDLE_VALUE) {
    return 0;
  }
  /* Not the heap, which a crash may have broken */
  syms = VirtualAlloc(NULL, n * sizeof(IMAGE_SYMBOL), MEM_COMMIT, PAGE_READWRITE);
  if (syms && SetFilePointer(f, nt->FileHeader.PointerToSymbolTable, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
      ReadFile(f, syms, n * sizeof(IMAGE_SYMBOL), &got, NULL) && got == n * sizeof(IMAGE_SYMBOL) &&
      ReadFile(f, &strs_size, 4, &got, NULL) && got == 4 && strs_size > 4 && strs_size < (64u << 20)) {
    strs = VirtualAlloc(NULL, strs_size, MEM_COMMIT, PAGE_READWRITE);
    if (strs && !(ReadFile(f, strs + 4, strs_size - 4, &got, NULL) && got == strs_size - 4)) {
      VirtualFree(strs, 0, MEM_RELEASE);
      strs = NULL;
    }
  }
  CloseHandle(f);
  for (i = 0; syms && i < n; i += 1 + syms[i].NumberOfAuxSymbols) {
    IMAGE_SYMBOL *s = &syms[i];
    DWORD at;

    if (s->SectionNumber <= 0 || s->SectionNumber > nt->FileHeader.NumberOfSections || !ISFCN(s->Type)) {
      continue;
    }
    at = sec[s->SectionNumber - 1].VirtualAddress + s->Value;
    if (at <= rva && (!best || at > best_rva)) {
      best = s;
      best_rva = at;
    }
  }
  if (best) {
    char shrt[9] = {0};
    const char *s = shrt;

    if (best->N.Name.Short) {
      memcpy(shrt, best->N.ShortName, 8);
    } else if (strs && best->N.Name.Long < strs_size) {
      s = strs + best->N.Name.Long;
    }
    snprintf(name, size, "%s", s[0] == '_' ? s + 1 : s); /* the C compiler puts _ in front */
    *off = rva - best_rva;
  }
  if (strs) {
    VirtualFree(strs, 0, MEM_RELEASE);
  }
  if (syms) {
    VirtualFree(syms, 0, MEM_RELEASE);
  }
  return best && name[0];
}

/* where(), and the function if it is known. */
static void where_named(const void *a, char *buf, size_t size) {
  char name[128] = "";
  unsigned long off = 0;
  size_t n;

  where(a, buf, size);
  n = strlen(buf);
  if (n < size && symbol_of(a, name, sizeof(name), &off)) {
    snprintf(buf + n, size - n, " in %s+%lx", name, off);
  }
}

static int game_code(const void *a) {
  HMODULE m = module_of(a);

  return m && (m == GetModuleHandleA(NULL) || m == GetModuleHandleA("leon.dll") || m == GetModuleHandleA("claire.dll"));
}

/* The GameCube's processor doesn't stop on an integer division by zero, or on the most negative number divided by -1:
   it gives a quotient of 0, or -1 for a negative dividend divided as signed, and the game goes on. An x86 processor
   stops, so here the game's divisions get that result and go on. Each place is logged once. */
static LONG WINAPI divide(EXCEPTION_POINTERS *e) {
  static const void *seen[64];
  static int num_seen;
  DWORD code = e->ExceptionRecord->ExceptionCode;
  CONTEXT *c = e->ContextRecord;
  const unsigned char *p = (const unsigned char *)c->Eip;
  int len = 2, mod, reg, rm, i;
  DWORD a, q;
  char at[256];

  if ((code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_INT_OVERFLOW) || !game_code(p) || p[0] != 0xF7) {
    return EXCEPTION_CONTINUE_SEARCH;
  }
  mod = p[1] >> 6;
  reg = p[1] >> 3 & 7;
  rm = p[1] & 7;
  if (reg != 6 && reg != 7) { /* div, idiv */
    return EXCEPTION_CONTINUE_SEARCH;
  }
  if (mod != 3 && rm == 4) {
    len++;
    if (mod == 0 && (p[2] & 7) == 5) {
      len += 4;
    }
  } else if (mod == 0 && rm == 5) {
    len += 4;
  }
  if (mod == 1) {
    len += 1;
  } else if (mod == 2) {
    len += 4;
  }
  a = c->Eax;
  q = reg == 7 && (LONG)c->Edx < 0 ? 0xFFFFFFFF : 0;
  c->Edx = code == EXCEPTION_INT_OVERFLOW ? a + q : a; /* the remainder, dividend - quotient * divisor */
  c->Eax = q;
  c->Eip += len;
  for (i = 0; i < num_seen && seen[i] != p; i++) {
  }
  if (i == num_seen && num_seen < (int)SDL_arraysize(seen)) {
    seen[num_seen++] = p;
    where_named(p, at, sizeof(at));
    pc_log("%s at %s: went on with %ld, as the GameCube does",
           code == EXCEPTION_INT_OVERFLOW ? "division overflow" : "division by zero", at, (long)q);
  }
  return EXCEPTION_CONTINUE_EXECUTION;
}

/* What the game was doing: read last, as the game's data may be what broke. */
static void log_game(void) {
  PC_LIVE s;
  unsigned t;

  if (!pc_in_game()) {
    pc_log("  not in a game");
    return;
  }
  pc_live_read(&s);
  t = s.play_time / 60;
  pc_log("  game: %s, %s, room %X camera %d, at %d %d %d, life %d, %s, play time %u:%02u:%02u", s.player, s.scenario,
         s.room, s.cut, s.x, s.y, s.z, s.life, s.ammo < 0 ? "nothing in hand" : s.weapon, t / 3600, t / 60 % 60,
         t % 60);
  pc_flags_log();
}

static LONG WINAPI crash(EXCEPTION_POINTERS *e) {
  static int once;
  CONTEXT *c = e->ContextRecord;
  void **bp = (void **)c->Ebp;
  char at[256];
  int i;

  if (once++) { /* a crash while reporting one */
    return EXCEPTION_EXECUTE_HANDLER;
  }
  where_named(e->ExceptionRecord->ExceptionAddress, at, sizeof(at));
  pc_log("crash: code %08lx at %s, access %p", e->ExceptionRecord->ExceptionCode, at,
         (void *)e->ExceptionRecord->ExceptionInformation[1]);
  pc_log("  eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx", c->Eax, c->Ebx, c->Ecx,
         c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
  for (i = 0; i < 16 && !IsBadReadPtr(bp, 8) && bp[0] > (void *)bp; i++, bp = bp[0]) {
    where_named(bp[1], at, sizeof(at));
    pc_log("  from %s", at);
  }
  log_game();
  tell_stop("it crashed.");
  return EXCEPTION_EXECUTE_HANDLER;
}

/* Loads and unloads both modules twice, to check that they link against the program and can be loaded again. */
static int test_modules(void) {
  static const char *names[2] = {"leon.dll", "claire.dll"};
  int i;

  for (i = 0; i < 4; i++) {
    const char *name = names[i & 1];
    HMODULE h = LoadLibraryA(name);

    if (!h) {
      pc_log("%s: LoadLibrary error %lu", name, GetLastError());
      return 1;
    }
    pc_log("%s at %p, _prolog %p, _epilog %p", name, (void *)h, (void *)GetProcAddress(h, "_prolog"),
           (void *)GetProcAddress(h, "_epilog"));
    FreeLibrary(h);
    if (GetModuleHandleA(name)) {
      pc_log("%s stayed loaded", name);
      return 1;
    }
  }
  return 0;
}

static unsigned button_mask(const char *s) {
  static const struct {
    const char *name;
    unsigned bit;
  } tbl[] = {{"left", PAD_LEFT}, {"right", PAD_RIGHT}, {"down", PAD_DOWN}, {"up", PAD_UP},  {"z", PAD_Z},
             {"r", PAD_R},       {"l", PAD_L},         {"a", PAD_A},       {"b", PAD_B},    {"x", PAD_X},
             {"y", PAD_Y},       {"start", PAD_START}};
  unsigned i;

  for (i = 0; i < SDL_arraysize(tbl); i++) {
    if (strcmp(s, tbl[i].name) == 0) {
      return tbl[i].bit;
    }
  }
  pc_fatal("unknown button %s", s);
}

static void usage(void) {
  puts("biotofu [options]\n"
       "  --iso FILE           disc image (default: the one chosen before, else one next to biotofu.exe, else asks)\n"
       "  --fast               don't wait for real time\n"
       "  --saves DIR          folder for the memory cards (default: saves next to biotofu.exe if it exists, else %APPDATA%/biotofu)\n"
       "  --textures DIR       folder of replacement textures (default: textures next to biotofu.exe)\n"
       "  --dump-textures DIR  save the game's own textures, named as replacements\n"
       "  --scale N            draw at N times 640x480, 1 to 8 (default: 1, with replacement textures 2)\n"
       "  --no-movies          skip all movies\n"
       "  --press N[+LEN]:BUTTON  press a button for LEN (4) retraces from retrace N (a b x y z l r start up down left right)\n"
       "  --room N:SRR         go to room SRR (hex: stage, room) from retrace N\n"
       "  --key N:NAME         send a key to the window (F11 for fullscreen, Escape to leave it)\n"
       "  --shot N:FILE.bmp    save the picture shown after retrace N\n"
       "  --wav FILE.wav       write the sound to a file\n"
       "  --stop N             quit at retrace N\n"
       "  --trace N            list the draw calls made during retrace N\n"
       "  --test-modules       load and unload leon.dll and claire.dll, then quit\n"
       "Keys: arrows D-pad, WASD stick, X=A, Z=B, C=X, V=Y, Enter=Start, Q=L, E=R, Tab=Z, F11 fullscreen");
  exit(0);
}

int main(int argc, char **argv) {
  int i;

  AddVectoredExceptionHandler(1, divide);
  SetUnhandledExceptionFilter(crash);
  for (i = 1; i < argc; i++) {
    const char *a = argv[i];
    char *arg;
    unsigned n;

    if (strcmp(a, "--test-modules") == 0) {
      return test_modules();
    }
    if (strcmp(a, "--fast") == 0) {
      pc_fast = 1;
      continue;
    }
    if (strcmp(a, "--no-movies") == 0) {
      pc_no_movies = 1;
      continue;
    }
    if (a[0] != '-' || i + 1 >= argc) {
      usage();
    }
    arg = argv[++i];
    if (strcmp(a, "--iso") == 0) {
      pc_iso_path = arg;
      continue;
    }
    if (strcmp(a, "--saves") == 0) {
      pc_saves_path = arg;
      continue;
    }
    if (strcmp(a, "--textures") == 0) {
      pc_textures_path = arg;
      continue;
    }
    if (strcmp(a, "--dump-textures") == 0) {
      pc_dump_path = arg;
      continue;
    }
    if (strcmp(a, "--wav") == 0) {
      pc_sound_wav(arg);
      continue;
    }
    n = strtoul(arg, &arg, 0);
    if (strcmp(a, "--scale") == 0 && n >= 1 && n <= 8) {
      pc_scale = n;
    } else if (strcmp(a, "--trace") == 0) {
      pc_trace_at = n;
    } else if (strcmp(a, "--stop") == 0) {
      pc_script_stop(n);
    } else if (strcmp(a, "--press") == 0 && (*arg == ':' || *arg == '+')) {
      unsigned len = 4;

      if (*arg == '+') {
        len = strtoul(arg + 1, &arg, 0);
      }
      if (*arg != ':') {
        usage();
      }
      pc_script_press(n, len, button_mask(arg + 1));
    } else if (strcmp(a, "--room") == 0 && *arg == ':') {
      pc_script_room(n, strtoul(arg + 1, NULL, 16));
    } else if (strcmp(a, "--key") == 0 && *arg == ':') {
      pc_script_key(n, arg + 1);
    } else if (strcmp(a, "--shot") == 0 && *arg == ':') {
      pc_script_shot(n, arg + 1);
    } else {
      usage();
    }
  }
  if (!pc_fast) {
    open_log();
    pc_log("BioTofu built %s %s: %s", __DATE__, __TIME__, GetCommandLineA());
  }
  pc_disc_find();
  if (!pc_scale) {
    pc_scale = SDL_clamp(pc_setting_int("scale", 0), 0, 8);
  }
  /* settings.ini: textures=0 for none, else a folder; without it, the textures folder next to the program. */
  if (!pc_textures_path && pc_setting("textures")) {
    const char *t = pc_setting("textures");

    if (strcmp(t, "0") == 0) {
      pc_no_textures = 1;
    } else if (*t && strcmp(t, "1") != 0) {
      pc_textures_path = SDL_strdup(t); /* the setting can change while this stays */
    }
  }
  Dol_main();
  return 0;
}
