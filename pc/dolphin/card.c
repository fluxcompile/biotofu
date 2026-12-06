/* Memory cards: each slot is a folder of .gci files (a card directory entry, then the file's sectors). Only this
   game's files are read. Everything is done at once, so the result is ready when the game asks for it. */

#include "os_types.h"
#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define SECTOR 0x2000
#define BLOCKS 251 /* a 16 Mbit card without its 5 system blocks */
#define FILES 127
#define NO_ADDR 0xFFFFFFFF /* no banner, icon or comment */
#define FIRST_BLOCK 5
#define SECONDS_TO_2000 946684800 /* from 1970, the clock the card uses */

/* Sizes in a file: a banner is 96 by 32, an icon 32 by 32; format 1 is 8 bits with a palette, 2 is 16 bits. */
#define BANNER_8 0xC00
#define BANNER_16 0x1800
#define ICON_8 0x400
#define ICON_16 0x800
#define PALETTE 0x200

enum { READY = 0, NO_CARD = -3, NO_FILE = -4, IO_ERROR = -5, EXISTS = -7, NO_ENTRY = -8, NO_SPACE = -9, LIMIT = -11 };

/* A directory entry, as on the card: the numbers are big-endian. */
typedef struct CARD_DIR {
  char game[4];
  char company[2];
  uchar pad6;
  uchar banner_format;
  char name[32];
  ulong time;
  ulong icon_addr;
  ushort icon_format;
  ushort icon_speed;
  uchar permission;
  uchar copy_times;
  ushort start_block;
  ushort blocks;
  uchar pad3A[2];
  ulong comment_addr;
} CARD_DIR;
_Static_assert(sizeof(CARD_DIR) == 0x40, "CARD_DIR");

typedef struct CARD_FILE {
  long chan;
  long no;
  long offset;
  long length;
  ushort block;
  ushort pad12;
} CARD_FILE;

typedef struct SLOT {
  int mounted;
  long result;
  CARD_DIR dir[FILES]; /* blocks is 0 in a free one */
  char *path[FILES];
} SLOT;

static SLOT slot[2];
const char *pc_saves_path;

static const char *folder(long chan) {
  static char buf[1024];
  SDL_PathInfo info;
  char *path;

  /* A "saves" folder next to the program wins over the user's application data. */
  if (!pc_saves_path) {
    SDL_asprintf(&path, "%ssaves", SDL_GetBasePath());
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
      SDL_free(path);
      path = pc_pref_path();
      if (!path) {
        pc_fatal("no folder for saves: %s", SDL_GetError());
      }
    }
    pc_saves_path = path;
  }
  snprintf(buf, sizeof(buf), "%s/card_%c", pc_saves_path, chan ? 'b' : 'a');
  return buf;
}

static int in_use(SLOT *s, long no) {
  return no >= 0 && no < FILES && s->dir[no].blocks != 0;
}

static long done(long chan, long result) {
  slot[chan].result = result;
  return result;
}

/* Reads or writes part of a .gci file. */
static int transfer(const char *path, int write, void *buf, size_t len, long ofs) {
  SDL_IOStream *io = SDL_IOFromFile(path, write ? "r+b" : "rb");
  int ok;

  if (!io) {
    return 0;
  }
  ok = SDL_SeekIO(io, ofs, SDL_IO_SEEK_SET) == ofs &&
       (write ? SDL_WriteIO(io, buf, len) : SDL_ReadIO(io, buf, len)) == len;
  return SDL_CloseIO(io) && ok;
}

static void scan(long chan) {
  SLOT *s = &slot[chan];
  const char *dir = folder(chan);
  char **list;
  int count = 0;
  int i;
  int n = 0;

  for (i = 0; i < FILES; i++) {
    SDL_free(s->path[i]);
    s->path[i] = NULL;
  }
  memset(s->dir, 0, sizeof(s->dir));
  SDL_CreateDirectory(dir);
  list = SDL_GlobDirectory(dir, "*.gci", SDL_GLOB_CASEINSENSITIVE, &count);
  for (i = 0; i < count && n < FILES; i++) {
    CARD_DIR *d = &s->dir[n];
    SDL_PathInfo info;
    char *path;

    SDL_asprintf(&path, "%s/%s", dir, list[i]);
    if (transfer(path, 0, d, sizeof(*d), 0) && memcmp(d->game, PC_GAME_ID, 6) == 0 && d->blocks != 0 &&
        SDL_GetPathInfo(path, &info) && info.size == sizeof(*d) + BE16(d->blocks) * SECTOR) {
      s->path[n++] = path;
    } else {
      pc_log("%s is not a save of this game", path);
      memset(d, 0, sizeof(*d));
      SDL_free(path);
    }
  }
  SDL_free(list);
}

static void set_time(CARD_DIR *d) {
  time_t t = time(NULL);

  /* Seconds of local time since 2000. */
  t = _mkgmtime(localtime(&t));
  d->time = BE32((ulong)(t - SECONDS_TO_2000));
}

static void file_info(long chan, long no, CARD_FILE *f) {
  f->chan = chan;
  f->no = no;
  f->offset = 0;
  f->length = BE16(slot[chan].dir[no].blocks) * SECTOR;
  f->block = BE16(slot[chan].dir[no].start_block);
}

static long find(long chan, const char *name) {
  long i;

  for (i = 0; i < FILES; i++) {
    if (in_use(&slot[chan], i) && strncmp(slot[chan].dir[i].name, name, 32) == 0) {
      return i;
    }
  }
  return NO_FILE;
}

void CARDInit(void) {
}

long CARDProbe(long chan) {
  return 1;
}

long CARDGetResultCode(long chan) {
  return slot[chan].result;
}

long CARDMountAsync(long chan, void *work, CARDCallback detach, CARDCallback attach) {
  scan(chan);
  slot[chan].mounted = 1;
  return done(chan, READY);
}

long CARDUnmount(long chan) {
  if (!slot[chan].mounted) {
    return NO_CARD;
  }
  slot[chan].mounted = 0;
  return done(chan, NO_CARD);
}

long CARDGetMemSize(long chan, ushort *size) {
  *size = 16;
  return slot[chan].mounted ? READY : NO_CARD;
}

long CARDGetSectorSize(long chan, ulong *size) {
  *size = SECTOR;
  return slot[chan].mounted ? READY : NO_CARD;
}

long CARDGetEncoding(long chan, ushort *encode) {
  *encode = 0;
  return slot[chan].mounted ? READY : NO_CARD;
}

/* The game only offers to format a broken card, and these never are. Saves are not deleted here. */
long CARDFormatAsync(long chan, CARDCallback cb) {
  return done(chan, slot[chan].mounted ? READY : NO_CARD);
}

long CARDCheckAsync(long chan, CARDCallback cb) {
  return done(chan, slot[chan].mounted ? READY : NO_CARD);
}

long CARDFreeBlocks(long chan, long *bytes, long *files) {
  long blocks = BLOCKS;
  long i;

  if (!slot[chan].mounted) {
    return NO_CARD;
  }
  *files = FILES;
  for (i = 0; i < FILES; i++) {
    if (in_use(&slot[chan], i)) {
      blocks -= BE16(slot[chan].dir[i].blocks);
      (*files)--;
    }
  }
  *bytes = blocks > 0 ? blocks * SECTOR : 0;
  return READY;
}

long CARDOpen(long chan, char *name, void *fi) {
  long no;

  if (!slot[chan].mounted) {
    return NO_CARD;
  }
  no = find(chan, name);
  if (no < 0) {
    return no;
  }
  file_info(chan, no, fi);
  return READY;
}

long CARDClose(void *fi) {
  return slot[((CARD_FILE *)fi)->chan].mounted ? READY : NO_CARD;
}

long CARDCreateAsync(long chan, char *name, ulong size, void *fi, CARDCallback cb) {
  SLOT *s = &slot[chan];
  CARD_DIR *d;
  SDL_IOStream *io;
  long bytes, files, no, i;
  char file[33];
  void *data;
  int ok;

  if (CARDFreeBlocks(chan, &bytes, &files) != READY) {
    return done(chan, NO_CARD);
  }
  if (find(chan, name) >= 0) {
    return done(chan, EXISTS);
  }
  if (files == 0) {
    return done(chan, NO_ENTRY);
  }
  if (size > bytes) {
    return done(chan, NO_SPACE);
  }
  for (no = 0; in_use(s, no); no++) {
  }
  snprintf(file, sizeof(file), "%s", name);
  for (i = 0; file[i]; i++) {
    if (file[i] < ' ' || strchr("\\/:*?\"<>|", file[i])) {
      file[i] = '_';
    }
  }
  d = &s->dir[no];
  memset(d, 0, sizeof(*d));
  memcpy(d->game, PC_GAME_ID, 6);
  d->pad6 = 0xFF;
  strncpy(d->name, name, sizeof(d->name));
  d->icon_addr = NO_ADDR;
  d->permission = 4; /* public */
  d->start_block = BE16(FIRST_BLOCK);
  d->pad3A[0] = d->pad3A[1] = 0xFF;
  d->comment_addr = NO_ADDR;
  set_time(d);
  SDL_free(s->path[no]);
  SDL_asprintf(&s->path[no], "%s/08-GHAE-%s.gci", folder(chan), file);
  /* Never replaces a file that was skipped when the card was read. */
  io = SDL_GetPathInfo(s->path[no], NULL) ? NULL : SDL_IOFromFile(s->path[no], "wb");
  if (!io) {
    pc_log("can't create %s: %s", s->path[no], SDL_GetError());
    return done(chan, IO_ERROR);
  }
  d->blocks = BE16(size / SECTOR);
  data = SDL_calloc(1, size);
  ok = SDL_WriteIO(io, d, sizeof(*d)) == sizeof(*d) && SDL_WriteIO(io, data, size) == size;
  SDL_free(data);
  if (!SDL_CloseIO(io) || !ok) {
    SDL_RemovePath(s->path[no]);
    d->blocks = 0;
    return done(chan, IO_ERROR);
  }
  file_info(chan, no, fi);
  return done(chan, READY);
}

long CARDDeleteAsync(long chan, char *name, CARDCallback cb) {
  long no;

  if (!slot[chan].mounted) {
    return done(chan, NO_CARD);
  }
  no = find(chan, name);
  if (no < 0) {
    return done(chan, no);
  }
  if (!SDL_RemovePath(slot[chan].path[no])) {
    return done(chan, IO_ERROR);
  }
  slot[chan].dir[no].blocks = 0;
  return done(chan, READY);
}

static long access_file(CARD_FILE *f, int write, void *buf, long len, long ofs) {
  SLOT *s = &slot[f->chan];

  if (!s->mounted) {
    return done(f->chan, NO_CARD);
  }
  if (!in_use(s, f->no)) {
    return done(f->chan, NO_FILE);
  }
  if (ofs < 0 || len < 0 || ofs + len > f->length) {
    return done(f->chan, LIMIT);
  }
  return done(f->chan, transfer(s->path[f->no], write, buf, len, sizeof(CARD_DIR) + ofs) ? READY : IO_ERROR);
}

long CARDReadAsync(void *fi, void *buf, long len, long ofs, CARDCallback cb) {
  return access_file(fi, 0, buf, len, ofs);
}

long CARDWriteAsync(void *fi, void *buf, long len, long ofs, CARDCallback cb) {
  return access_file(fi, 1, buf, len, ofs);
}

/* Where the banner, the icons and the data start in the file. */
static void set_offsets(CARDStat *stat) {
  ulong ofs = stat->iconAddr;
  int tlut = 0;
  int i;

  stat->offsetBanner = stat->offsetBannerTlut = stat->offsetIconTlut = NO_ADDR;
  if (ofs == NO_ADDR) {
    ofs = 0;
  }
  if ((stat->bannerFormat & 3) == 1) {
    stat->offsetBanner = ofs;
    stat->offsetBannerTlut = ofs + BANNER_8;
    ofs += BANNER_8 + PALETTE;
  } else if ((stat->bannerFormat & 3) == 2) {
    stat->offsetBanner = ofs;
    ofs += BANNER_16;
  }
  for (i = 0; i < 8; i++) {
    int format = stat->iconFormat >> (i * 2) & 3;

    stat->offsetIcon[i] = format == 1 || format == 2 ? ofs : NO_ADDR;
    if (format == 1) {
      ofs += ICON_8;
      tlut = 1;
    } else if (format == 2) {
      ofs += ICON_16;
    }
  }
  if (tlut) {
    stat->offsetIconTlut = ofs;
    ofs += PALETTE;
  }
  stat->offsetData = ofs;
}

long CARDGetStatus(long chan, long no, CARDStat *stat) {
  CARD_DIR *d;

  if (!slot[chan].mounted) {
    return NO_CARD;
  }
  if (!in_use(&slot[chan], no)) {
    return NO_FILE;
  }
  d = &slot[chan].dir[no];
  memcpy(stat->fileName, d->name, sizeof(stat->fileName));
  stat->length = BE16(d->blocks) * SECTOR;
  stat->time = BE32(d->time);
  memcpy(stat->gameName, d->game, sizeof(stat->gameName));
  memcpy(stat->company, d->company, sizeof(stat->company));
  stat->bannerFormat = d->banner_format;
  stat->iconAddr = BE32(d->icon_addr);
  stat->iconFormat = BE16(d->icon_format);
  stat->iconSpeed = BE16(d->icon_speed);
  stat->commentAddr = BE32(d->comment_addr);
  set_offsets(stat);
  return READY;
}

long CARDSetStatusAsync(long chan, long no, CARDStat *stat, CARDCallback cb) {
  CARD_DIR *d;

  if (!slot[chan].mounted) {
    return done(chan, NO_CARD);
  }
  if (!in_use(&slot[chan], no)) {
    return done(chan, NO_FILE);
  }
  d = &slot[chan].dir[no];
  d->banner_format = stat->bannerFormat;
  d->icon_addr = BE32(stat->iconAddr);
  d->icon_format = BE16(stat->iconFormat);
  d->icon_speed = BE16(stat->iconSpeed);
  d->comment_addr = BE32(stat->commentAddr);
  set_time(d);
  return done(chan, transfer(slot[chan].path[no], 1, d, sizeof(*d), 0) ? READY : IO_ERROR);
}
