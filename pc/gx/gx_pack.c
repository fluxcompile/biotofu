/* Replacement textures: PNG or DDS files with the names Dolphin gives the textures,
   tex1_WIDTHxHEIGHT_TEXTUREHASH[_PALETTEHASH]_FORMAT, in any subfolder. "$" in place of one of the two hashes stands for
   any. The hash is XXH64 (seed 0) of the memory the console would read. */

#include "gx/gx.h"
#include "platform/gl.h"
#include "platform/pc.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BC7 98 /* DXGI_FORMAT_BC7_UNORM */

typedef unsigned long long u64;

typedef struct ENTRY {
  const char *name; /* file name in path */
  size_t len;       /* without the extension */
  char *path;       /* below dir */
} ENTRY;

const char *pc_textures_path;
const char *pc_dump_path;
int pc_no_textures;
static char dir[1024];
static ENTRY *entry;
static int num_entry;

#define P1 0x9E3779B185EBCA87ull
#define P2 0xC2B2AE3D27D4EB4Full
#define P3 0x165667B19E3779F9ull
#define P4 0x85EBCA77C2B2AE63ull
#define P5 0x27D4EB2F165667C5ull

static u64 rotl(u64 x, int n) {
  return x << n | x >> (64 - n);
}

static u64 get64(const uchar *p) {
  u64 v;

  memcpy(&v, p, 8);
  return v;
}

static u64 round64(u64 a, u64 v) {
  return rotl(a + v * P2, 31) * P1;
}

static u64 xxh64(const uchar *p, size_t n) {
  const uchar *end = p + n;
  unsigned v;
  u64 h = P5;
  int i;

  if (n >= 32) {
    u64 a[4] = {P1 + P2, P2, 0, 0 - P1};

    for (; end - p >= 32; p += 32) {
      for (i = 0; i < 4; i++) {
        a[i] = round64(a[i], get64(p + i * 8));
      }
    }
    h = rotl(a[0], 1) + rotl(a[1], 7) + rotl(a[2], 12) + rotl(a[3], 18);
    for (i = 0; i < 4; i++) {
      h = (h ^ round64(0, a[i])) * P1 + P4;
    }
  }
  h += n;
  for (; end - p >= 8; p += 8) {
    h = rotl(h ^ round64(0, get64(p)), 27) * P1 + P4;
  }
  if (end - p >= 4) {
    memcpy(&v, p, 4);
    h = rotl(h ^ v * P1, 23) * P2 + P3;
    p += 4;
  }
  for (; p < end; p++) {
    h = rotl(h ^ *p * P5, 11) * P1;
  }
  h = (h ^ h >> 33) * P2;
  h = (h ^ h >> 29) * P3;
  return h ^ h >> 32;
}

static int compare(const ENTRY *a, const ENTRY *b) {
  int d = SDL_strncasecmp(a->name, b->name, a->len < b->len ? a->len : b->len);

  return d ? d : (int)a->len - (int)b->len;
}

static int compare_entry(const void *a, const void *b) {
  return compare(a, b);
}

static int is_texture(const char *path, const char **name, const char **ext) {
  const char *c;

  *name = path;
  *ext = strrchr(path, '.');
  for (c = path; *c; c++) {
    if (*c == '/' || *c == '\\') {
      *name = c + 1;
    }
  }
  return *ext && SDL_strncasecmp(*name, "tex1_", 5) == 0 &&
         (SDL_strcasecmp(*ext, ".dds") == 0 || SDL_strcasecmp(*ext, ".png") == 0);
}

int pc_textures_count(const char *path) {
  const char *name, *ext;
  char **files = SDL_GlobDirectory(path, NULL, 0, NULL);
  int i, n = 0;

  for (i = 0; files && files[i]; i++) {
    n += is_texture(files[i], &name, &ext);
  }
  SDL_free(files);
  return n;
}

const char *pc_textures_in_use(int *count) {
  *count = num_entry;
  return num_entry ? dir : NULL;
}

/* Lists the folder: --textures or the one in the settings, else "textures" next to the program.
   Returns the number of replacement textures. */
int gx_pack_init(void) {
  SDL_PathInfo info;
  char **files;
  int i, n = 0;

  if (pc_no_textures) {
    return 0;
  }
  if (pc_textures_path) {
    SDL_strlcpy(dir, pc_textures_path, sizeof(dir));
  } else {
    SDL_snprintf(dir, sizeof(dir), "%stextures", SDL_GetBasePath());
  }
  if (!SDL_GetPathInfo(dir, &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
    if (pc_textures_path) {
      pc_log("no folder %s", dir);
    }
    return 0;
  }
  files = SDL_GlobDirectory(dir, NULL, 0, &n);
  entry = malloc((n + 1) * sizeof(*entry));
  for (i = 0; i < n; i++) {
    const char *name, *ext;

    if (is_texture(files[i], &name, &ext)) {
      entry[num_entry].name = name;
      entry[num_entry].len = ext - name;
      entry[num_entry++].path = files[i];
    }
  }
  qsort(entry, num_entry, sizeof(*entry), compare_entry);
  pc_log("%d replacement textures in %s", num_entry, dir);
  return num_entry;
}

static const ENTRY *find(const char *name) {
  ENTRY key = {name, strlen(name)};

  return bsearch(&key, entry, num_entry, sizeof(*entry), compare_entry);
}

/* The hash of the part of the palette that the texture uses. */
static u64 palette_hash(const GX_TEX *t, ulong size, const uchar *pal) {
  const uchar *s = t->image;
  ulong lo = 0xFFFF;
  ulong hi = 0;
  ulong i, v;

  /* Steps by half a byte: for C8 and C14X2 each index is looked at more than once, which changes nothing. */
  for (i = 0; i < size * 2; i++) {
    if (t->fmt == GX_TF_C4) {
      v = s[i / 2] >> (i & 1) * 4 & 15;
    } else if (t->fmt == GX_TF_C8) {
      v = s[i / 2];
    } else {
      v = (s[(i / 2) & ~1] << 8 | s[(i / 2) | 1]) & 0x3FFF;
    }
    lo = v < lo ? v : lo;
    hi = v > hi ? v : hi;
  }
  return xxh64(pal + lo * 2, (hi + 1 - lo) * 2);
}

/* The bound texture gets the picture of a DDS file. Returns its size in memory, 0 = can't be used. */
static ulong load_dds(const char *path) {
  size_t len;
  uchar *d = SDL_LoadFile(path, &len);
  ulong size = 0;
  ulong ofs = 128;
  ulong block = 16;
  ulong w, h;
  GLenum fmt = 0;

  if (d && len >= 128 && memcmp(d, "DDS ", 4) == 0) {
    h = *(ulong *)(d + 12);
    w = *(ulong *)(d + 16);
    if (memcmp(d + 84, "DX10", 4) == 0 && len >= 148 && *(ulong *)(d + 128) == BC7) {
      fmt = GL_COMPRESSED_RGBA_BPTC_UNORM;
      ofs = 148;
    } else if (memcmp(d + 84, "DXT5", 4) == 0) {
      fmt = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
    } else if (memcmp(d + 84, "DXT3", 4) == 0) {
      fmt = GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
    } else if (memcmp(d + 84, "DXT1", 4) == 0) {
      fmt = GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
      block = 8;
    }
    if (fmt && w && h && w <= 8192 && h <= 8192) {
      size = (w + 3) / 4 * ((h + 3) / 4) * block;
      if (size > len - ofs) {
        size = 0;
      } else {
        glCompressedTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, size, d + ofs);
      }
    }
  }
  SDL_free(d);
  return size;
}

static ulong load_png(const char *path) {
  SDL_Surface *png = SDL_LoadPNG(path);
  SDL_Surface *s = png ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32) : NULL;
  ulong size = 0;

  if (s) {
    glPixelStorei(GL_UNPACK_ROW_LENGTH, s->pitch / 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s->w, s->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    size = s->w * s->h * 4;
  }
  SDL_DestroySurface(s);
  SDL_DestroySurface(png);
  return size;
}

/* The name of t; tex_hash and pal_hash are its parts. pal is the palette, NULL if t has none. */
static void get_name(char *name, char *tex_hash, char *pal_hash, const GX_TEX *t, ulong size, const uchar *pal) {
  sprintf(tex_hash, "%016llx", xxh64(t->image, size));
  sprintf(pal_hash, "%016llx", pal ? palette_hash(t, size, pal) : 0);
  if (pal) {
    sprintf(name, "tex1_%dx%d_%s_%s_%d", t->w, t->h, tex_hash, pal_hash, t->fmt);
  } else {
    sprintf(name, "tex1_%dx%d_%s_%d", t->w, t->h, tex_hash, t->fmt);
  }
}

/* The bound texture gets the replacement of t, if there is one. Returns its size in memory, 0 = there is none. */
ulong gx_pack_load(const GX_TEX *t, ulong size, const uchar *pal) {
  char name[128], path[2048];
  char tex_hash[20], pal_hash[20];
  const ENTRY *e;
  ulong got;

  if (!num_entry) {
    return 0;
  }
  get_name(name, tex_hash, pal_hash, t, size, pal);
  e = find(name);
  if (!e && pal) {
    sprintf(name, "tex1_%dx%d_%s_$_%d", t->w, t->h, tex_hash, t->fmt);
    e = find(name);
  }
  if (!e && pal) {
    sprintf(name, "tex1_%dx%d_$_%s_%d", t->w, t->h, pal_hash, t->fmt);
    e = find(name);
  }
  if (!e) {
    return 0;
  }
  snprintf(path, sizeof(path), "%s/%s", dir, e->path);
  got = SDL_strcasecmp(e->name + e->len, ".png") == 0 ? load_png(path) : load_dds(path);
  if (!got) {
    pc_log("%s can't be used", path);
  }
  return got;
}

/* --dump-textures: saves the game's own texture, decoded to RGBA pixels, under its name. */
void gx_pack_dump(const GX_TEX *t, ulong size, const uchar *pal, void *pixels, int stride) {
  char name[128], path[2048];
  char tex_hash[20], pal_hash[20];
  SDL_Surface *s;

  get_name(name, tex_hash, pal_hash, t, size, pal);
  SDL_CreateDirectory(pc_dump_path);
  snprintf(path, sizeof(path), "%s/%s.png", pc_dump_path, name);
  if (SDL_GetPathInfo(path, NULL)) {
    return;
  }
  s = SDL_CreateSurfaceFrom(t->w, t->h, SDL_PIXELFORMAT_RGBA32, pixels, stride * 4);
  if (!SDL_SavePNG(s, path)) {
    pc_log("%s: %s", path, SDL_GetError());
  }
  SDL_DestroySurface(s);
}
