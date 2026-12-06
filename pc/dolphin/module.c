/* leon.rel and claire.rel are leon.dll and claire.dll here. The file from the disc is still read, but only its header
   counts: it says which of the two is meant. */

#include "os_types.h"
#include "platform/pc.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct REL_HEAD {
  uchar id[4];
  uchar pad4[0x30];
  void (*prolog)(void); /* 0x34 */
  void (*epilog)(void); /* 0x38 */
} REL_HEAD;

static HMODULE loaded;

long OSLink(REL_HEAD *m, void *bss) {
  const char *name = m->id[3] == 1 ? "leon.dll" : "claire.dll";

  loaded = LoadLibraryA(name);
  if (!loaded) {
    pc_fatal("%s: LoadLibrary error %lu", name, GetLastError());
  }
  m->prolog = (void (*)(void))GetProcAddress(loaded, "_prolog");
  m->epilog = (void (*)(void))GetProcAddress(loaded, "_epilog");
  if (!m->prolog || !m->epilog) {
    pc_fatal("%s: no _prolog or _epilog", name);
  }
  return 1;
}

void *pc_module_sym(const char *name) {
  return loaded ? (void *)GetProcAddress(loaded, name) : NULL;
}

long OSUnlink(REL_HEAD *m) {
  FreeLibrary(loaded);
  loaded = NULL;
  return 1;
}
