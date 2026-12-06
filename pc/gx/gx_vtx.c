/* Vertices. The game writes them to the graphics FIFO, big-endian, after GXBegin. When the announced number has
   arrived they are transformed and lit here, and drawn. */

#include "gx/gx.h"
#include "platform/pc.h"

#include <math.h>
#include <string.h>

typedef struct IN { /* what one vertex brought along */
  ulong pos_mtx;
  ulong tex_mtx[MAX_COORDS];
  float pos[3], nrm[9], col[2][4], tex[8][2];
} IN;

static void flush(void);

static uchar fifo[0x100000];
static ulong fifo_len, fifo_want;
static long prim, vtx_fmt, vtx_num;
static GX_VTX out[0x10000];

static const uchar comp_size[8] = {1, 1, 2, 2, 4};
static const uchar color_size[8] = {2, 3, 4, 2, 3, 4};

static long attr_comps(long attr, const GX_FMT *f) {
  if (attr == GX_VA_POS) {
    return f->cnt ? 3 : 2;
  }
  if (attr == GX_VA_NRM || attr == GX_VA_NBT) {
    return f->cnt || attr == GX_VA_NBT ? 9 : 3;
  }
  return f->cnt ? 2 : 1;
}

static ulong attr_size(long attr, const GX_FMT *f) {
  if (attr < GX_VA_POS) { /* matrix indices */
    return 1;
  }
  if (attr == GX_VA_CLR0 || attr == GX_VA_CLR1) {
    return color_size[f->type];
  }
  return attr_comps(attr, f) * comp_size[f->type];
}

void GXBegin(long type, long fmt, ushort n) {
  ulong size = 0;
  long i;

  if (fifo_want) {
    pc_log("GXBegin: only %lu of %lu vertex bytes arrived (next from %p)", fifo_len, fifo_want,
           __builtin_return_address(0));
  }
  for (i = 0; i < GX_VA_MAX_ATTR; i++) {
    if (gx.desc[i] == GX_DIRECT) {
      size += attr_size(i, &gx.fmt[fmt & 7][i]);
    } else if (gx.desc[i]) {
      size += gx.desc[i] - 1; /* an index of 1 or 2 bytes */
    }
  }
  prim = type;
  vtx_fmt = fmt;
  vtx_num = n;
  fifo_len = 0;
  fifo_want = size * n;
  if (fifo_want > sizeof(fifo)) {
    pc_fatal("GXBegin: too many vertices");
  }
}

static void put(ulong v, ulong n) {
  if (fifo_want == 0) {
    static int told;

    if (!told) {
      told = 1;
      pc_log("vertex data without GXBegin");
    }
    return;
  }
  while (n && fifo_len < fifo_want) {
    fifo[fifo_len++] = v >> (--n * 8);
  }
  if (fifo_len == fifo_want) {
    flush();
  }
}

void gx_wg_u8(uchar v) {
  put(v, 1);
}

void gx_wg_s8(signed char v) {
  put((uchar)v, 1);
}

void gx_wg_u16(ushort v) {
  put(v, 2);
}

void gx_wg_s16(short v) {
  put((ushort)v, 2);
}

void gx_wg_u32(ulong v) {
  put(v, 4);
}

void gx_wg_s32(long v) {
  put(v, 4);
}

void gx_wg_f32(float v) {
  ulong u;

  memcpy(&u, &v, 4);
  put(u, 4);
}

/* Reads components. FIFO data is big-endian; arrays are the game's own memory, little-endian like the files. */
static void read_comps(float *d, const uchar *p, long n, long type, long frac, int big) {
  float scale = 1.0f / (1 << frac);
  ushort h;
  ulong w;

  for (; n > 0; n--) {
    switch (type) {
    case GX_U8:
      *d++ = *p++ * scale;
      break;
    case GX_S8:
      *d++ = (signed char)*p++ * scale;
      break;
    case GX_U16:
    case GX_S16:
      h = big ? p[0] << 8 | p[1] : p[1] << 8 | p[0];
      *d++ = (type == GX_U16 ? h : (short)h) * scale;
      p += 2;
      break;
    default:
      w = big ? p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3] : p[3] << 24 | p[2] << 16 | p[1] << 8 | p[0];
      memcpy(d++, &w, 4);
      p += 4;
      break;
    }
  }
}

static void read_color(float *d, const uchar *p, long type) {
  ulong v;

  d[3] = 255.0f;
  switch (type) {
  case GX_RGB565:
    v = p[0] << 8 | p[1];
    d[0] = (v >> 11) * 255 / 31;
    d[1] = (v >> 5 & 63) * 255 / 63;
    d[2] = (v & 31) * 255 / 31;
    break;
  case GX_RGBA4:
    d[0] = (p[0] >> 4) * 17;
    d[1] = (p[0] & 15) * 17;
    d[2] = (p[1] >> 4) * 17;
    d[3] = (p[1] & 15) * 17;
    break;
  case GX_RGBA6:
    v = p[0] << 16 | p[1] << 8 | p[2];
    d[0] = (v >> 18) * 255 / 63;
    d[1] = (v >> 12 & 63) * 255 / 63;
    d[2] = (v >> 6 & 63) * 255 / 63;
    d[3] = (v & 63) * 255 / 63;
    break;
  default:
    d[0] = p[0];
    d[1] = p[1];
    d[2] = p[2];
    if (type == GX_RGBA8) {
      d[3] = p[3];
    }
    break;
  }
}

static float dot3(const float *a, const float *b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/* Sum of the lights of a channel, for components first to last (0 to 2 color, 3 alpha). */
static void light_add(float *sum, const GX_CHAN *c, const float *pos, const float *nrm, long first, long last) {
  long i, j;

  for (i = 0; i < 8; i++) {
    const GX_LIGHT *l = &gx.light[i];
    float dir[3], d, d2, cs, k;
    float att = 1.0f;
    float diff = 1.0f;

    if (!(c->mask >> i & 1)) {
      continue;
    }
    for (j = 0; j < 3; j++) {
      dir[j] = l->pos[j] - pos[j];
    }
    d2 = dot3(dir, dir);
    d = sqrtf(d2);
    for (j = 0; d > 0.0f && j < 3; j++) {
      dir[j] /= d;
    }
    if (c->attn != 2) {
      if (c->attn == 0) { /* specular: pos is the direction to the light, dir the half angle */
        cs = dot3(nrm, l->pos) >= 0.0f ? dot3(nrm, l->dir) : 0.0f;
        cs = cs < 0.0f ? 0.0f : cs;
        k = l->k[0] + l->k[1] * cs + l->k[2] * cs * cs;
      } else { /* spot */
        cs = dot3(dir, l->dir);
        cs = cs < 0.0f ? 0.0f : cs;
        k = l->k[0] + l->k[1] * d + l->k[2] * d2;
      }
      att = l->a[0] + l->a[1] * cs + l->a[2] * cs * cs;
      att = att > 0.0f && k != 0.0f ? att / k : 0.0f;
    }
    if (c->diff) {
      diff = dot3(dir, nrm);
      if (c->diff == 2 && diff < 0.0f) {
        diff = 0.0f;
      }
    }
    for (j = first; j <= last; j++) {
      sum[j] += att * diff * (&l->color.r)[j];
    }
  }
}

static void light_chan(float *res, const GX_CHAN *c, const float *vcol, const GXColor *amb, const GXColor *mat,
                       const float *pos, const float *nrm, long first, long last) {
  const uchar *areg = &amb->r;
  const uchar *mreg = &mat->r;
  float sum[4];
  long j;

  for (j = first; j <= last; j++) {
    sum[j] = c->enable ? (c->amb_src ? vcol[j] : areg[j]) : 255.0f;
  }
  if (c->enable) {
    light_add(sum, c, pos, nrm, first, last);
  }
  for (j = first; j <= last; j++) {
    long s = sum[j] < 0.0f ? 0 : sum[j] > 255.0f ? 255 : (long)sum[j];
    long m = c->mat_src ? vcol[j] : mreg[j];

    res[j] = (m * (s + (s >> 7))) >> 8;
  }
}

static const uchar *read_vertex(IN *in, const uchar *p) {
  long i;

  memset(in, 0, sizeof(*in));
  in->pos_mtx = gx.cur_mtx;
  for (i = 0; i < MAX_COORDS; i++) {
    in->tex_mtx[i] = gx.gen[i].mtx;
  }
  for (i = 0; i < 4; i++) {
    in->col[0][i] = in->col[1][i] = 255.0f;
  }
  for (i = 0; i < GX_VA_MAX_ATTR; i++) {
    const GX_FMT *f = &gx.fmt[vtx_fmt][i];
    const uchar *s = p;
    int big = 1;

    if (gx.desc[i] == GX_NONE) {
      continue;
    }
    if (gx.desc[i] == GX_DIRECT) {
      p += attr_size(i, f);
    } else {
      ulong idx = gx.desc[i] == GX_INDEX8 ? p[0] : p[0] << 8 | p[1];

      p += gx.desc[i] - 1;
      if (gx.array[i].p == NULL) {
        continue;
      }
      s = gx.array[i].p + idx * gx.array[i].stride;
      big = 0;
    }
    if (i == GX_VA_PNMTXIDX) {
      in->pos_mtx = *s;
    } else if (i < GX_VA_POS) {
      in->tex_mtx[i - GX_VA_TEX0MTXIDX] = *s;
    } else if (i == GX_VA_POS) {
      read_comps(in->pos, s, attr_comps(i, f), f->type, f->frac, big);
    } else if (i == GX_VA_NRM || i == GX_VA_NBT) {
      /* Normals have a fixed point: 6 bits as bytes, 14 as halfwords. */
      read_comps(in->nrm, s, attr_comps(i, f), f->type, f->type == GX_S8 ? 6 : f->type == GX_S16 ? 14 : 0, big);
    } else if (i == GX_VA_CLR0 || i == GX_VA_CLR1) {
      read_color(in->col[i - GX_VA_CLR0], s, f->type);
      if (f->cnt == 0) { /* no alpha */
        in->col[i - GX_VA_CLR0][3] = 255.0f;
      }
    } else if (i <= GX_VA_TEX7) {
      read_comps(in->tex[i - GX_VA_TEX0], s, attr_comps(i, f), f->type, f->frac, big);
    }
  }
  return p;
}

static void make_coord(GX_VTX *o, const IN *in, long n) {
  float v[4] = {0, 0, 1, 1};
  float *t = o->tex[n];
  long src = gx.gen[n].src;
  long j;

  if (gx.gen[n].func == GX_TG_SRTG) { /* a color used as coordinates */
    t[0] = o->col[src == GX_TG_COLOR1][0] / 255.0f;
    t[1] = o->col[src == GX_TG_COLOR1][1] / 255.0f;
    t[2] = 1.0f;
    return;
  }
  if (src == GX_TG_POS) {
    memcpy(v, in->pos, 12);
  } else if (src <= GX_TG_TANGENT) {
    memcpy(v, in->nrm + (src - GX_TG_NRM) * 3, 12);
  } else if (src <= GX_TG_TEX7) {
    memcpy(v, in->tex[src - GX_TG_TEX0], 8);
  } else if (src <= GX_TG_TEXCOORD6) {
    memcpy(v, o->tex[src - GX_TG_TEXCOORD0], 8);
  }
  for (j = 0; j < 3; j++) {
    const float *m = gx.mtx[(in->tex_mtx[n] + j) & (MTX_ROWS - 1)];

    t[j] = j == 2 && gx.gen[n].func != GX_TG_MTX3x4 ? 1.0f : dot3(m, v) + m[3];
  }
}

static void flush(void) {
  const uchar *p = fifo;
  IN in;
  long v, i;

  fifo_want = 0;
  for (v = 0; v < vtx_num; v++) {
    GX_VTX *o = &out[v];
    float ep[3], en[3];

    p = read_vertex(&in, p);
    for (i = 0; i < 3; i++) {
      const float *m = gx.mtx[(in.pos_mtx + i) & (MTX_ROWS - 1)];

      ep[i] = dot3(m, in.pos) + m[3];
      en[i] = dot3(gx.nrm[(in.pos_mtx + i) & 31], in.nrm);
    }
    for (i = 0; i < 4; i++) {
      o->pos[i] = dot3(gx.proj[i], ep) + gx.proj[i][3];
    }
    if (gx.desc[GX_VA_NRM] || gx.desc[GX_VA_NBT]) {
      float len = sqrtf(dot3(en, en));

      for (i = 0; len > 0.0f && i < 3; i++) {
        en[i] /= len;
      }
    }
    for (i = 0; i < 2; i++) {
      if (i < gx.num_chans) {
        light_chan(o->col[i], &gx.chan[i], in.col[i], &gx.amb[i], &gx.mat[i], ep, en, 0, 2);
        light_chan(o->col[i], &gx.chan[i + 2], in.col[i], &gx.amb[i], &gx.mat[i], ep, en, 3, 3);
      } else {
        memcpy(o->col[i], in.col[i], sizeof(in.col[i]));
      }
    }
    for (i = 0; i < gx.num_gens && i < MAX_COORDS; i++) {
      make_coord(o, &in, i);
    }
    for (i = 0; i < 4; i++) {
      o->col[0][i] /= 255.0f;
      o->col[1][i] /= 255.0f;
    }
  }
  gx_draw(out, vtx_num, prim);
}
