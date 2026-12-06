/* Textures: the console's block formats are decoded to RGBA8 and kept as OpenGL textures. Image and palette memory is
   big-endian, as the hardware reads it. */

#include "gx/gx.h"
#include "platform/gl.h"
#include "platform/pc.h"

#include <string.h>

#define MAX_TEX 2048
#define NUM_TLUT 20
#define MAX_PACK 0x18000000 /* bytes of replacement textures kept */
#define FMT_COPY 0x100 /* TEX.fmt: a framebuffer copy */
#define X5(v) (((v) & 31) << 3 | ((v) & 31) >> 2) /* 5 bits to 8 */
#define X3(v) (((v) & 7) << 5 | ((v) & 7) << 2 | ((v) & 7) >> 1) /* 3 bits to 8 */

typedef struct TEX {
  const void *image;
  ushort w, h;
  ushort fmt;
  ushort tlut_fmt;
  ulong hash;
  ulong tlut_hash;
  ulong bytes;
  ulong epoch; /* when hash was last compared with memory */
  ulong used;
  ulong pack; /* size of the replacement texture, 0 = not replaced */
  GLuint id;
} TEX;

static TEX tex[MAX_TEX];
static int num_tex;
static ulong pack_bytes;
static ulong epoch = 1;
static ulong use_count;
static GX_TEX bound[MAX_MAPS];
static struct {
  uchar data[0x8000];
  ulong fmt, num;
} tlut[NUM_TLUT];
static ulong pixels[1024 * 1024];

void gx_tex_changed(void) {
  epoch++;
}

/* Bits per pixel, and the size of a block */
static int block(long fmt, long *bw, long *bh) {
  switch (fmt) {
  case GX_TF_I4:
  case GX_TF_C4:
  case GX_TF_CMPR:
    *bw = *bh = 8;
    return 4;
  case GX_TF_I8:
  case GX_TF_IA4:
  case GX_TF_C8:
    *bw = 8;
    *bh = 4;
    return 8;
  case GX_TF_RGBA8:
    *bw = *bh = 4;
    return 32;
  default: /* IA8, RGB565, RGB5A3, C14X2 */
    *bw = *bh = 4;
    return 16;
  }
}

ulong gx_tex_size(long w, long h, long fmt) {
  long bw, bh;
  int bpp = block(fmt, &bw, &bh);

  return (w + bw - 1) / bw * bw * ((h + bh - 1) / bh * bh) * bpp / 8;
}

static ulong hash(const void *p, ulong n) {
  const ulong *s = p;
  ulong h = 0x811C9DC5 ^ n;

  for (n /= 4; n; n--) {
    h = (h ^ *s++) * 0x01000193;
    h ^= h >> 15;
  }
  return h;
}

void gx_tlut_load(const GX_TLUT *t, ulong name) {
  ulong n = t->num * 2;

  if (name >= NUM_TLUT || n > sizeof(tlut[0].data)) {
    pc_fatal("GXLoadTlut: name %lu, %lu entries", name, t->num);
  }
  memcpy(tlut[name].data, t->data, n);
  tlut[name].fmt = t->fmt;
  tlut[name].num = t->num;
}

void gx_tex_load(const GX_TEX *t, long map) {
  if (map >= 0 && map < MAX_MAPS) {
    bound[map] = *t;
  }
}

const GX_TEX *gx_tex_bound(long map) {
  return &bound[map];
}

static ulong pack(ulong r, ulong g, ulong b, ulong a) {
  return r | g << 8 | b << 16 | a << 24;
}

static ulong color16(ulong v, long fmt) {
  switch (fmt) {
  case GX_TL_IA8: /* alpha first */
    return pack(v & 255, v & 255, v & 255, v >> 8);
  case GX_TL_RGB565:
    return pack(X5(v >> 11), (v >> 5 & 63) << 2 | (v >> 9 & 3), X5(v), 255);
  default: /* RGB5A3 */
    if (v & 0x8000) {
      return pack(X5(v >> 10), X5(v >> 5), X5(v), 255);
    }
    return pack((v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17, X3(v >> 12));
  }
}

static ulong tlut_color(ulong i, long t) {
  return color16(tlut[t].data[i * 2] << 8 | tlut[t].data[i * 2 + 1], tlut[t].fmt);
}

static void decode_cmpr(const uchar *s, ulong *d, long pitch) {
  int sub, x, y;

  for (sub = 0; sub < 4; sub++, s += 8) {
    ulong c0 = s[0] << 8 | s[1];
    ulong c1 = s[2] << 8 | s[3];
    ulong c[4] = {color16(c0, GX_TL_RGB565), color16(c1, GX_TL_RGB565)};
    uchar *p = (uchar *)c;
    ulong *o = d + (sub >> 1) * 4 * pitch + (sub & 1) * 4;

    for (x = 0; x < 3; x++) {
      p[8 + x] = c0 > c1 ? (p[x] * 5 + p[4 + x] * 3) >> 3 : (p[x] + p[4 + x]) >> 1;
      p[12 + x] = c0 > c1 ? (p[x] * 3 + p[4 + x] * 5) >> 3 : p[8 + x];
    }
    p[11] = 255;
    p[15] = c0 > c1 ? 255 : 0;
    for (y = 0; y < 4; y++) {
      for (x = 0; x < 4; x++) {
        o[y * pitch + x] = c[s[4 + y] >> (6 - x * 2) & 3];
      }
    }
  }
}

static ulong texel(const GX_TEX *t, const uchar *s, long i) {
  ulong v;

  switch (t->fmt) {
  case GX_TF_I4:
    return (s[i / 2] >> (i & 1 ? 0 : 4) & 15) * 0x11111111;
  case GX_TF_I8:
    return s[i] * 0x01010101;
  case GX_TF_IA4:
    v = (s[i] & 15) * 17;
    return pack(v, v, v, (s[i] >> 4) * 17);
  case GX_TF_RGBA8: /* alpha and red first, green and blue 32 bytes later */
    return pack(s[i * 2 + 1], s[i * 2 + 32], s[i * 2 + 33], s[i * 2]);
  case GX_TF_C4:
    return tlut_color(s[i / 2] >> (i & 1 ? 0 : 4) & 15, t->tlut);
  case GX_TF_C8:
    return tlut_color(s[i], t->tlut);
  }
  v = s[i * 2] << 8 | s[i * 2 + 1];
  /* IA8, RGB565 and RGB5A3 are in the order of the palette formats. */
  return t->fmt == GX_TF_C14X2 ? tlut_color(v & 0x3FFF, t->tlut) : color16(v, t->fmt - GX_TF_IA8 + GX_TL_IA8);
}

static void decode(const GX_TEX *t, ulong *d, long pitch) {
  const uchar *s = t->image;
  long bw, bh, bx, by, i;
  int bpp = block(t->fmt, &bw, &bh);

  for (by = 0; by < t->h; by += bh) {
    for (bx = 0; bx < t->w; bx += bw) {
      ulong *o = d + by * pitch + bx;

      if (t->fmt == GX_TF_CMPR) {
        decode_cmpr(s, o, pitch);
      } else {
        for (i = 0; i < bw * bh; i++) {
          o[i / bw * pitch + i % bw] = texel(t, s, i);
        }
      }
      s += bw * bh * bpp / 8;
    }
  }
}

static void pack_free(TEX *t) {
  if (t->pack) {
    pack_bytes -= t->pack;
    t->pack = 0;
    t->image = NULL;
    glDeleteTextures(1, &t->id);
    glGenTextures(1, &t->id);
  }
}

/* Makes space for another replacement texture. Those of the current draw are the last ones used. */
static void pack_limit(void) {
  TEX *t;
  int i;

  while (pack_bytes > MAX_PACK) {
    t = NULL;
    for (i = 0; i < num_tex; i++) {
      if (tex[i].pack && (!t || tex[i].used < t->used)) {
        t = &tex[i];
      }
    }
    pack_free(t);
  }
}

static TEX *tex_new(void) {
  TEX *t = &tex[0];
  int i;

  if (num_tex < MAX_TEX) {
    t = &tex[num_tex++];
    glGenTextures(1, &t->id);
  } else {
    for (i = 1; i < MAX_TEX; i++) {
      if (tex[i].used < t->used) {
        t = &tex[i];
      }
    }
    pack_free(t);
  }
  return t;
}

static const TEX *tex_get(const GX_TEX *t) {
  int indexed = t->fmt >= GX_TF_C4 && t->fmt <= GX_TF_C14X2;
  ulong tfmt = indexed ? tlut[t->tlut].fmt : 0;
  ulong size = gx_tex_size(t->w, t->h, t->fmt);
  ulong h = 0;
  ulong th = 0;
  int have = 0;
  long bw, bh, pitch, rows, i;
  TEX *c;

  if (indexed) {
    ulong n = t->fmt == GX_TF_C4 ? 16 : t->fmt == GX_TF_C8 ? 256 : 0x4000;

    th = hash(tlut[t->tlut].data, (tlut[t->tlut].num < n ? tlut[t->tlut].num : n) * 2);
  }
  use_count++;
  for (i = 0; i < num_tex; i++) {
    c = &tex[i];
    if (c->image != t->image) {
      continue;
    }
    if (c->fmt == FMT_COPY) {
      /* Good until the game writes to that memory. */
      if (c->epoch != epoch && c->hash != hash(c->image, c->bytes)) {
        c->image = NULL;
        continue;
      }
    } else {
      if (c->w != t->w || c->h != t->h || c->fmt != t->fmt || c->tlut_fmt != tfmt || c->tlut_hash != th) {
        continue;
      }
      if (c->epoch != epoch) {
        if (!have) {
          h = hash(t->image, size);
          have = 1;
        }
        if (c->hash != h) {
          continue;
        }
      }
    }
    c->epoch = epoch;
    c->used = use_count;
    return c;
  }
  if (!have) {
    h = hash(t->image, size);
  }
  block(t->fmt, &bw, &bh);
  pitch = (t->w + bw - 1) / bw * bw;
  rows = (t->h + bh - 1) / bh * bh;
  if (pitch * rows > (long)(sizeof(pixels) / sizeof(pixels[0]))) {
    pc_fatal("texture too big: %d x %d", t->w, t->h);
  }
  pack_limit();
  c = tex_new();
  c->image = t->image;
  c->w = t->w;
  c->h = t->h;
  c->fmt = t->fmt;
  c->tlut_fmt = tfmt;
  c->hash = h;
  c->tlut_hash = th;
  c->epoch = epoch;
  c->used = use_count;
  glBindTexture(GL_TEXTURE_2D, c->id);
  c->pack = gx_pack_load(t, size, indexed ? tlut[t->tlut].data : NULL);
  pack_bytes += c->pack;
  if (!c->pack || pc_dump_path) {
    decode(t, pixels, pitch);
  }
  if (pc_dump_path) {
    gx_pack_dump(t, size, indexed ? tlut[t->tlut].data : NULL, pixels, pitch);
  }
  if (!c->pack) {
    glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  }
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
  return c;
}

/* Texture that will hold a framebuffer copy to dest. */
GLuint gx_tex_copy_target(void *dest, long w, long h) {
  TEX *t = NULL;
  int i;

  for (i = 0; i < num_tex; i++) {
    if (tex[i].image == dest) {
      if (tex[i].fmt == FMT_COPY && !t) {
        t = &tex[i];
      } else {
        tex[i].image = NULL;
      }
    }
  }
  if (!t) {
    t = tex_new();
    t->fmt = 0;
  }
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, t->id);
  if (t->fmt != FMT_COPY || t->w != w || t->h != h) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w * pc_scale, h * pc_scale, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
  }
  t->image = dest;
  t->w = w;
  t->h = h;
  t->fmt = FMT_COPY;
  return t->id;
}

/* The copy is done: note what the memory holds now, to see later if the game replaced it. */
void gx_tex_copied(void *dest, ulong bytes, GLuint id) {
  int i;

  for (i = 0; i < num_tex; i++) {
    if (tex[i].id == id) {
      tex[i].bytes = bytes;
      tex[i].hash = hash(dest, bytes);
      tex[i].epoch = epoch;
      tex[i].used = ++use_count;
    }
  }
}

/* A replaced texture has more texels than pixels to cover, so it is always filtered when it shrinks. */
static GLuint sampler(const GX_TEX *t, int replaced) {
  static const GLint wrap[4] = {GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE};
  static GLuint tbl[4][4][2][2];
  int min = replaced || t->min == 1 || t->min == 3 || t->min == 5; /* no mipmaps: only the filter inside a level counts */
  int mag = t->mag & 1;
  GLuint *s = &tbl[t->wrap_s & 3][t->wrap_t & 3][min][mag];

  if (!*s) {
    glGenSamplers(1, s);
    glSamplerParameteri(*s, GL_TEXTURE_WRAP_S, wrap[t->wrap_s & 3]);
    glSamplerParameteri(*s, GL_TEXTURE_WRAP_T, wrap[t->wrap_t & 3]);
    glSamplerParameteri(*s, GL_TEXTURE_MIN_FILTER, min ? GL_LINEAR : GL_NEAREST);
    glSamplerParameteri(*s, GL_TEXTURE_MAG_FILTER, mag ? GL_LINEAR : GL_NEAREST);
  }
  return *s;
}

void gx_tex_bind_all(ulong used) {
  const TEX *t;
  int i;

  for (i = 0; i < MAX_MAPS; i++) {
    if ((used >> i & 1) && bound[i].image && bound[i].w && bound[i].h) {
      glActiveTexture(GL_TEXTURE0 + i);
      t = tex_get(&bound[i]);
      glBindTexture(GL_TEXTURE_2D, t->id);
      glBindSampler(i, sampler(&bound[i], t->pack != 0));
    }
  }
}
