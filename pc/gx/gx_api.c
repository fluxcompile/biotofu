/* GX functions: state, matrices, lights. */

#include "gx/gx.h"
#include "platform/pc.h"

#include <string.h>

#define STAGE(s) (&gx.frag.stage[(s) & (MAX_STAGES - 1)])

GX_STATE gx;
static struct { /* framebuffer copies */
  long l, t, w, h, dw, dh, fmt;
} copy;

#define PAT {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}}
GXRenderModeObj GXNtsc240Ds = {1, 640, 240, 240, 40, 0, 640, 480, 0, 0, 0, PAT, {0, 0, 21, 22, 21, 0, 0}};
GXRenderModeObj GXNtsc480Int = {0, 640, 480, 480, 40, 0, 640, 480, 1, 0, 0, PAT, {0, 0, 21, 22, 21, 0, 0}};
GXRenderModeObj GXNtsc480IntDf = {0, 640, 480, 480, 40, 0, 640, 480, 1, 0, 0, PAT, {8, 8, 10, 12, 10, 8, 8}};
GXRenderModeObj GXNtsc480IntAa = {0, 640, 242, 480, 40, 0, 640, 480, 1, 0, 1, PAT, {4, 8, 12, 16, 12, 8, 4}};

/* Vertex description */
void GXClearVtxDesc(void) {
  memset(gx.desc, 0, sizeof(gx.desc));
}

void GXSetVtxDesc(long attr, long type) {
  if (attr >= 0 && attr < GX_VA_MAX_ATTR) {
    gx.desc[attr] = type;
  }
}

void GXSetVtxAttrFmt(long fmt, long attr, long cnt, long type, uchar frac) {
  if (attr >= 0 && attr < GX_VA_MAX_ATTR) {
    gx.fmt[fmt & 7][attr].cnt = cnt;
    gx.fmt[fmt & 7][attr].type = type;
    gx.fmt[fmt & 7][attr].frac = frac;
  }
}

void GXSetArray(long attr, void *base, uchar stride) {
  if (attr >= 0 && attr < GX_VA_MAX_ATTR) {
    gx.array[attr].p = base;
    gx.array[attr].stride = stride;
  }
}

void GXInvalidateVtxCache(void) {
}

/* Matrices */
void GXLoadPosMtxImm(Mtx m, ulong id) {
  if (id <= MTX_ROWS - 3) {
    memcpy(gx.mtx[id], m, sizeof(Mtx));
  }
}

void GXLoadNrmMtxImm(Mtx m, ulong id) {
  int i;

  if (id < 30) {
    for (i = 0; i < 3; i++) {
      memcpy(gx.nrm[id + i], m[i], 12);
    }
  }
}

void GXLoadTexMtxImm(float m[][4], ulong id, long type) {
  if (id <= MTX_ROWS - 3) {
    memcpy(gx.mtx[id], m, type == 1 ? 32 : 48);
  }
}

void GXSetCurrentMtx(ulong id) {
  gx.cur_mtx = id;
}

void GXSetProjection(Mtx44 m, long type) {
  memcpy(gx.proj, m, sizeof(Mtx44));
  gx.proj_type = type;
}

void GXSetViewport(float l, float t, float w, float h, float n, float f) {
  gx.vp[0] = l;
  gx.vp[1] = t;
  gx.vp[2] = w;
  gx.vp[3] = h;
  gx.vp[4] = n;
  gx.vp[5] = f;
}

void GXSetViewportJitter(float l, float t, float w, float h, float n, float f, ulong field) {
  GXSetViewport(l, t, w, h, n, f);
}

void GXSetScissor(ulong l, ulong t, ulong w, ulong h) {
  gx.sc[0] = l;
  gx.sc[1] = t;
  gx.sc[2] = w;
  gx.sc[3] = h;
}

void GXGetScissor(ulong *l, ulong *t, ulong *w, ulong *h) {
  *l = gx.sc[0];
  *t = gx.sc[1];
  *w = gx.sc[2];
  *h = gx.sc[3];
}

void GXGetViewportv(float *vp) {
  memcpy(vp, gx.vp, sizeof(gx.vp));
}

void GXGetProjectionv(float *p) {
  int c = gx.proj_type == 1 ? 3 : 2;

  p[0] = gx.proj_type;
  p[1] = gx.proj[0][0];
  p[2] = gx.proj[0][c];
  p[3] = gx.proj[1][1];
  p[4] = gx.proj[1][c];
  p[5] = gx.proj[2][2];
  p[6] = gx.proj[2][3];
}

void GXProject(float x, float y, float z, Mtx m, float *pm, float *vp, float *sx, float *sy, float *sz) {
  float ex = m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3];
  float ey = m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3];
  float ez = m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3];
  float cx, cy, cz, wc;

  if (pm[0] == 0.0f) {
    cx = ex * pm[1] + ez * pm[2];
    cy = ey * pm[3] + ez * pm[4];
    cz = pm[6] + ez * pm[5];
    wc = 1.0f / -ez;
  } else {
    cx = pm[2] + ex * pm[1];
    cy = pm[4] + ey * pm[3];
    cz = pm[6] + ez * pm[5];
    wc = 1.0f;
  }
  *sx = vp[2] / 2.0f + vp[0] + wc * (cx * vp[2] / 2.0f);
  *sy = vp[3] / 2.0f + vp[1] + wc * (-cy * vp[3] / 2.0f);
  *sz = vp[5] + wc * (cz * (vp[5] - vp[4]));
}

void GXSetCullMode(long mode) {
  gx.cull = mode;
}

void GXSetLineWidth(uchar w, long ofs) {
  gx.line_width = w;
}

void GXSetPointSize(uchar w, long ofs) {
  gx.point_size = w;
}

/* Texture coordinates */
void GXSetNumTexGens(uchar n) {
  gx.num_gens = n;
}

void GXSetTexCoordGen2(long dst, long func, long src, ulong mtx, uchar normalize, ulong pt_mtx) {
  if (dst >= 0 && dst < MAX_COORDS) {
    gx.gen[dst].func = func;
    gx.gen[dst].src = src;
    gx.gen[dst].mtx = mtx;
    gx.gen[dst].normalize = normalize;
    gx.gen[dst].pt_mtx = pt_mtx;
  }
}

/* Lighting */
void GXSetNumChans(uchar n) {
  gx.num_chans = n;
}

void GXSetChanCtrl(long chan, uchar enable, long amb, long mat, ulong mask, long diff, long attn) {
  int i;

  for (i = 0; i < 4; i++) {
    if (chan == i || (chan == GX_COLOR0A0 && (i & 1) == 0) || (chan == GX_COLOR1A1 && (i & 1) == 1)) {
      gx.chan[i].enable = enable;
      gx.chan[i].amb_src = amb;
      gx.chan[i].mat_src = mat;
      gx.chan[i].mask = mask;
      gx.chan[i].diff = attn == 0 ? 0 : diff; /* specular: no diffuse term */
      gx.chan[i].attn = attn;
    }
  }
}

static void chan_color(GXColor *c, long chan, GXColor color) {
  if (chan == GX_COLOR0 || chan == GX_COLOR0A0) {
    c[0].r = color.r;
    c[0].g = color.g;
    c[0].b = color.b;
  }
  if (chan == GX_COLOR1 || chan == GX_COLOR1A1) {
    c[1].r = color.r;
    c[1].g = color.g;
    c[1].b = color.b;
  }
  if (chan == GX_ALPHA0 || chan == GX_COLOR0A0) {
    c[0].a = color.a;
  }
  if (chan == GX_ALPHA1 || chan == GX_COLOR1A1) {
    c[1].a = color.a;
  }
}

void GXSetChanAmbColor(long chan, GXColor color) {
  chan_color(gx.amb, chan, color);
}

void GXSetChanMatColor(long chan, GXColor color) {
  chan_color(gx.mat, chan, color);
}

void GXInitLightPos(GX_LIGHT *l, float x, float y, float z) {
  l->pos[0] = x;
  l->pos[1] = y;
  l->pos[2] = z;
}

void GXInitLightColor(GX_LIGHT *l, GXColor c) {
  l->color = c;
}

void GXInitLightAttn(GX_LIGHT *l, float a0, float a1, float a2, float k0, float k1, float k2) {
  l->a[0] = a0;
  l->a[1] = a1;
  l->a[2] = a2;
  l->k[0] = k0;
  l->k[1] = k1;
  l->k[2] = k2;
}

void GXLoadLightObjImm(GX_LIGHT *l, ulong id) {
  int i;

  for (i = 0; i < 8; i++) {
    if (id == 1u << i) {
      gx.light[i] = *l;
    }
  }
}

/* Texture environment */
void GXSetNumTevStages(uchar n) {
  gx.frag.num_stages = n < MAX_STAGES ? n : MAX_STAGES;
}

void GXSetTevOrder(long s, long coord, long map, long color) {
  STAGE(s)->coord = coord;
  STAGE(s)->map = map;
  STAGE(s)->chan = color;
}

void GXSetTevColorIn(long s, long a, long b, long c, long d) {
  uchar v[4] = {a, b, c, d};

  memcpy(STAGE(s)->cin, v, 4);
}

void GXSetTevAlphaIn(long s, long a, long b, long c, long d) {
  uchar v[4] = {a, b, c, d};

  memcpy(STAGE(s)->ain, v, 4);
}

void GXSetTevColorOp(long s, long op, long bias, long scale, uchar clamp, long out) {
  GX_STAGE *p = STAGE(s);

  p->cop = op;
  p->cbias = bias;
  p->cscale = scale;
  p->cclamp = clamp;
  p->cout = out;
}

void GXSetTevAlphaOp(long s, long op, long bias, long scale, uchar clamp, long out) {
  GX_STAGE *p = STAGE(s);

  p->aop = op;
  p->abias = bias;
  p->ascale = scale;
  p->aclamp = clamp;
  p->aout = out;
}

void GXSetTevOp(long s, long mode) {
  long c = s ? GX_CC_CPREV : GX_CC_RASC; /* previous or rasterized color */
  long a = s ? GX_CA_APREV : GX_CA_RASA;

  switch (mode) {
  case GX_MODULATE:
    GXSetTevColorIn(s, GX_CC_ZERO, GX_CC_TEXC, c, GX_CC_ZERO);
    GXSetTevAlphaIn(s, GX_CA_ZERO, GX_CA_TEXA, a, GX_CA_ZERO);
    break;
  case GX_DECAL:
    GXSetTevColorIn(s, c, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO);
    GXSetTevAlphaIn(s, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, a);
    break;
  case GX_BLEND:
    GXSetTevColorIn(s, c, GX_CC_ONE, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(s, GX_CA_ZERO, GX_CA_TEXA, a, GX_CA_ZERO);
    break;
  case GX_REPLACE:
    GXSetTevColorIn(s, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevAlphaIn(s, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    break;
  case GX_PASSCLR:
    GXSetTevColorIn(s, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, c);
    GXSetTevAlphaIn(s, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, a);
    break;
  }
  GXSetTevColorOp(s, 0, 0, 0, 1, 0);
  GXSetTevAlphaOp(s, 0, 0, 0, 1, 0);
}

void GXSetTevColor(long id, GXColor c) {
  long v[4] = {c.r, c.g, c.b, c.a};

  memcpy(gx.tev_reg[id & 3], v, sizeof(v));
}

void GXSetTevSwapMode(long s, long ras, long tex) {
  STAGE(s)->ras_swap = ras;
  STAGE(s)->tex_swap = tex;
}

void GXSetTevSwapModeTable(long t, long r, long g, long b, long a) {
  uchar v[4] = {r, g, b, a};

  memcpy(gx.frag.swap[t], v, 4);
}

void GXSetTevDirect(long s) {
}

/* Pixels */
void GXSetAlphaCompare(long c0, uchar r0, long op, long c1, uchar r1) {
  gx.frag.comp0 = c0;
  gx.frag.ref0 = r0;
  gx.frag.aop = op;
  gx.frag.comp1 = c1;
  gx.frag.ref1 = r1;
}

void GXSetBlendMode(long type, long src, long dst, long op) {
  gx.blend = type;
  gx.src = src;
  gx.dst = dst;
  gx.logic = op;
}

void GXSetColorUpdate(uchar on) {
  gx.color_update = on;
}

void GXSetAlphaUpdate(uchar on) {
  gx.alpha_update = on;
}

void GXSetZMode(uchar cmp, long func, uchar update) {
  gx.z_test = cmp;
  gx.z_func = func;
  gx.z_write = update;
}

/* Not needed: the shader's discard keeps rejected pixels out of the depth buffer, as "after texture" does. */
void GXSetZCompLoc(uchar before) {
}

void GXSetCopyFilter(uchar aa, void *sample, uchar vf, uchar *vfilter) {
}

void GXFlush(void) {
}

void GXPixModeSync(void) {
}

/* Textures */
void GXInitTexObj(GX_TEX *t, void *image, ushort w, ushort h, long fmt, long wrap_s, long wrap_t, uchar mipmap) {
  memset(t, 0, sizeof(GXTexObj));
  t->image = image;
  t->w = w;
  t->h = h;
  t->fmt = fmt;
  t->wrap_s = wrap_s;
  t->wrap_t = wrap_t;
  t->min = t->mag = 1;
}

void GXInitTexObjCI(GX_TEX *t, void *image, ushort w, ushort h, long fmt, long wrap_s, long wrap_t, uchar mipmap,
                    ulong tlut) {
  GXInitTexObj(t, image, w, h, fmt, wrap_s, wrap_t, mipmap);
  t->tlut = tlut;
}

void GXInitTexObjLOD(GX_TEX *t, long min, long mag, float min_lod, float max_lod, float bias, long clamp, long edge,
                     long aniso) {
  t->min = min;
  t->mag = mag;
}

void GXInitTlutObj(GX_TLUT *t, void *data, long fmt, ushort num) {
  t->data = data;
  t->fmt = fmt;
  t->num = num;
}

void GXLoadTexObj(GX_TEX *t, long map) {
  gx_tex_load(t, map);
}

void GXLoadTlut(GX_TLUT *t, ulong name) {
  gx_tlut_load(t, name);
}

void GXInvalidateTexAll(void) {
  gx_tex_changed();
}

ulong GXGetTexBufferSize(ushort w, ushort h, ulong fmt, uchar mipmap, uchar max_lod) {
  return gx_tex_size(w, h, fmt);
}

/* Framebuffer copies */
void GXSetTexCopySrc(ushort l, ushort t, ushort w, ushort h) {
  copy.l = l;
  copy.t = t;
  copy.w = w;
  copy.h = h;
}

void GXSetTexCopyDst(ushort w, ushort h, long fmt, uchar mipmap) {
  copy.dw = w;
  copy.dh = h;
  copy.fmt = fmt;
}

void GXCopyTex(void *dest, uchar clear) {
  gx_efb_copy(dest, copy.l, copy.t, copy.w, copy.h, copy.dw, copy.dh, copy.fmt, clear);
}

/* Start state */
void *GXInit(void *fifo, ulong size) {
  static const GXColor black = {0, 0, 0, 0};
  static const GXColor white = {255, 255, 255, 255};
  static const GXColor clear = {64, 64, 64, 255};
  Mtx id = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
  int i;

  memset(&gx, 0, sizeof(gx));
  gx.clear = clear;
  for (i = 0; i < MAX_COORDS; i++) {
    GXSetTexCoordGen2(i, GX_TG_MTX2x4, GX_TG_TEX0 + i, GX_IDENTITY, 0, GX_PTIDENTITY);
  }
  GXSetNumTexGens(1);
  GXSetLineWidth(6, 0);
  GXSetPointSize(6, 0);
  GXLoadPosMtxImm(id, 0);
  GXLoadNrmMtxImm(id, 0);
  GXLoadTexMtxImm(id, GX_IDENTITY, GX_MTX3x4);
  GXSetViewport(0, 0, 640, 480, 0, 1);
  GXSetCullMode(2);
  GXSetScissor(0, 0, 640, 480);
  GXSetChanCtrl(4, 0, 0, 1, 0, 0, 2);
  GXSetChanCtrl(5, 0, 0, 1, 0, 0, 2);
  GXSetChanAmbColor(4, black);
  GXSetChanAmbColor(5, black);
  GXSetChanMatColor(4, white);
  GXSetChanMatColor(5, white);
  for (i = 0; i < MAX_STAGES; i++) {
    GXSetTevOrder(i, i < 8 ? i : GX_NULL, i < 8 ? i : GX_NULL, i < 8 ? GX_COLOR0A0 : GX_NULL);
    GXSetTevOp(i, GX_REPLACE);
    gx.frag.stage[i].kc = 6; /* 1/4 */
  }
  GXSetNumTevStages(1);
  GXSetAlphaCompare(7, 0, 0, 7, 0);
  GXSetTevSwapModeTable(0, 0, 1, 2, 3);
  GXSetTevSwapModeTable(1, 0, 0, 0, 3);
  GXSetTevSwapModeTable(2, 1, 1, 1, 3);
  GXSetTevSwapModeTable(3, 2, 2, 2, 3);
  GXSetBlendMode(0, 4, 5, 0);
  GXSetColorUpdate(1);
  GXSetAlphaUpdate(1);
  GXSetZMode(1, 3, 1);
  gx_init_gl();
  return fifo;
}
