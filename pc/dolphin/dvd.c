/* Disc reads, from the user's disc image. */

#include "os_types.h"
#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

static PC_ISO disc;

/* Reads that finished; their callbacks run from pc_poll. */
static struct {
  void (*cb)(long result, DVDFileInfo *fi);
  long result;
  DVDFileInfo *fi;
} done[32];
static int num_done;

static void iso_read(ulong ofs, void *buf, ulong len) {
  if (!pc_iso_read(&disc, ofs, buf, len)) {
    pc_fatal("%s: can't read 0x%lx bytes at 0x%lx", pc_iso_path, len, ofs);
  }
}

void DVDInit(void) {
  const char *why;

  if (disc.io) {
    return;
  }
  if ((why = pc_iso_open(&disc, pc_iso_path))) {
    pc_fatal("%s: %s (use --iso FILE)", pc_iso_path, why);
  }
  if (memcmp(disc.head, PC_GAME_ID, 6) != 0) {
    pc_fatal("%s is not the US disc of Resident Evil 2 (%s)", pc_iso_path, PC_GAME_ID);
  }
}

long DVDConvertPathToEntrynum(char *path) {
  return pc_iso_find(&disc, path);
}

long DVDOpen(char *path, DVDFileInfo *fi) {
  long n = DVDConvertPathToEntrynum(path);
  unsigned size;

  if (n < 0 || pc_iso_is_dir(&disc, n)) {
    pc_log("DVDOpen: no file %s", path);
    return 0;
  }
  memset(fi, 0, sizeof(*fi));
  fi->startAddr = pc_iso_file(&disc, n, &size);
  fi->length = size;
  return 1;
}

long DVDClose(DVDFileInfo *fi) {
  return 1;
}

void pc_dvd_callbacks(void) {
  while (num_done > 0) {
    void (*cb)(long, DVDFileInfo *) = done[0].cb;
    long result = done[0].result;
    DVDFileInfo *fi = done[0].fi;

    num_done--;
    memmove(done, done + 1, num_done * sizeof(done[0]));
    cb(result, fi);
  }
}

long DVDReadPrio(DVDFileInfo *fi, void *addr, long length, long offset, long prio) {
  iso_read(fi->startAddr + offset, addr, length);
  fi->cb.transferredSize = length;
  fi->cb.state = 0;
  return length;
}

long DVDReadAsyncPrio(DVDFileInfo *fi, void *addr, long length, long offset, void *cb, long prio) {
  DVDReadPrio(fi, addr, length, offset, prio);
  if (cb) {
    if (num_done == SDL_arraysize(done)) {
      pc_fatal("DVDReadAsyncPrio: more than %d reads waiting", (int)SDL_arraysize(done));
    }
    done[num_done].cb = cb;
    done[num_done].result = length;
    done[num_done++].fi = fi;
  }
  return 1;
}

long DVDGetCommandBlockStatus(DVDCommandBlock *block) {
  pc_poll();
  return block->state;
}

long DVDGetTransferredSize(DVDFileInfo *fi) {
  return fi->cb.transferredSize;
}

long DVDGetDriveStatus(void) {
  return 0;
}

long DVDCheckDisk(void) {
  return 1;
}

long DVDCancel(DVDCommandBlock *block) {
  int i, n = 0;

  for (i = 0; i < num_done; i++) {
    if ((void *)done[i].fi != (void *)block) {
      done[n++] = done[i];
    }
  }
  num_done = n;
  return 0;
}
