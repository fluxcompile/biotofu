/* A GameCube disc image: its header and its file table. The table is a list of 12-byte entries, big-endian: the name
   (an offset in the names after the last entry, in the low 24 bits; a directory has 1 in the top byte), then for a
   file its offset and size, for a directory its parent and the index after its last child. Entry 0 is the root. */

#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <string.h>

#define DISC_MAGIC 0xC2339F3D /* at 0x1C of every GameCube disc */
#define HEAD_MAGIC 0x1C
#define HEAD_DOL 0x420        /* offset of main.dol */
#define HEAD_FST 0x424        /* offset of the file table */
#define HEAD_FST_SIZE 0x428
#define FST_MAX 0x1000000 /* bytes; the file table of a GameCube disc is far smaller */
#define ENTRY 12

unsigned pc_iso_be32(const unsigned char *p) {
  return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

int pc_iso_read(PC_ISO *d, unsigned long long ofs, void *buf, unsigned len) {
  return SDL_SeekIO(d->io, ofs, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(d->io, buf, len) == len;
}

const char *pc_iso_open(PC_ISO *d, const char *path) {
  unsigned size;

  memset(d, 0, sizeof(*d));
  if (!(d->io = SDL_IOFromFile(path, "rb"))) {
    return "the file can't be opened";
  }
  if (!pc_iso_read(d, 0, d->head, sizeof(d->head)) || pc_iso_be32(d->head + HEAD_MAGIC) != DISC_MAGIC) {
    pc_iso_close(d);
    return "it is not a GameCube disc image";
  }
  size = pc_iso_be32(d->head + HEAD_FST_SIZE);
  if (size < ENTRY || size > FST_MAX || !(d->fst = SDL_malloc(size + 1)) ||
      !pc_iso_read(d, pc_iso_be32(d->head + HEAD_FST), d->fst, size)) {
    pc_iso_close(d);
    return "its file table is damaged or cut short";
  }
  d->fst[size] = 0;
  d->fst_size = size;
  d->num_entries = pc_iso_be32(d->fst + 8);
  if (d->num_entries == 0 || d->num_entries > size / ENTRY) {
    pc_iso_close(d);
    return "its file table is damaged";
  }
  return NULL;
}

void pc_iso_close(PC_ISO *d) {
  if (d->io) {
    SDL_CloseIO(d->io);
  }
  SDL_free(d->fst);
  memset(d, 0, sizeof(*d));
}

unsigned pc_iso_dol(PC_ISO *d) {
  return pc_iso_be32(d->head + HEAD_DOL);
}

static unsigned field(PC_ISO *d, unsigned n, int i) {
  return pc_iso_be32(d->fst + n * ENTRY + i * 4);
}

int pc_iso_is_dir(PC_ISO *d, long n) {
  return field(d, n, 0) >> 24 != 0;
}

/* "" for a name outside the table. */
static const char *name_of(PC_ISO *d, unsigned n) {
  unsigned ofs = d->num_entries * ENTRY + (field(d, n, 0) & 0xFFFFFF);

  return ofs < d->fst_size ? (const char *)d->fst + ofs : "";
}

long pc_iso_find(PC_ISO *d, const char *path) {
  unsigned dir = 0;

  if (!d->fst) {
    return -1;
  }
  while (*path == '/') {
    path++;
  }
  while (*path) {
    size_t n = strcspn(path, "/");
    unsigned end = SDL_min(field(d, dir, 2), d->num_entries), i;

    for (i = dir + 1; i < end; i = pc_iso_is_dir(d, i) ? SDL_max(field(d, i, 2), i + 1) : i + 1) {
      const char *name = name_of(d, i);

      if (strlen(name) == n && SDL_strncasecmp(name, path, n) == 0) {
        break;
      }
    }
    if (i >= end) {
      return -1;
    }
    dir = i;
    path += n;
    while (*path == '/') {
      path++;
      if (!pc_iso_is_dir(d, i)) {
        return -1;
      }
    }
  }
  return dir;
}

unsigned pc_iso_file(PC_ISO *d, long n, unsigned *size) {
  *size = field(d, n, 2);
  return field(d, n, 1);
}
