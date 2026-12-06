#ifndef PC_GX_H
#define PC_GX_H

/* State of the graphics backend. The API functions (gx_api.c) only store it; drawing reads it. */

#include "gx_types.h"

#include <stddef.h>

#define MAX_STAGES 16
#define MAX_COORDS 8
#define MAX_MAPS 8
#define MTX_ROWS 64 /* gx.mtx: a matrix id is its first row */

/* The SDK's numbers for what the game passes in. */

enum { /* vertex attributes */
  GX_VA_PNMTXIDX = 0,
  GX_VA_TEX0MTXIDX = 1, /* to 8 */
  GX_VA_POS = 9,
  GX_VA_NRM = 10,
  GX_VA_CLR0 = 11,
  GX_VA_CLR1 = 12,
  GX_VA_TEX0 = 13, /* to 20 */
  GX_VA_TEX7 = 20,
  GX_VA_NBT = 25,
  GX_VA_MAX_ATTR = 26
};

enum { GX_NONE, GX_DIRECT, GX_INDEX8, GX_INDEX16 };          /* how an attribute arrives */
enum { GX_U8, GX_S8, GX_U16, GX_S16, GX_F32 };               /* component types */
enum { GX_RGB565, GX_RGB8, GX_RGBX8, GX_RGBA4, GX_RGBA6, GX_RGBA8 }; /* vertex color types */

enum { /* primitives */
  GX_QUADS = 0x80,
  GX_QUADS2 = 0x88,
  GX_TRIANGLES = 0x90,
  GX_TRIANGLESTRIP = 0x98,
  GX_TRIANGLEFAN = 0xA0,
  GX_LINES = 0xA8,
  GX_LINESTRIP = 0xB0,
  GX_POINTS = 0xB8
};

enum { /* texture formats */
  GX_TF_I4 = 0,
  GX_TF_I8 = 1,
  GX_TF_IA4 = 2,
  GX_TF_IA8 = 3,
  GX_TF_RGB565 = 4,
  GX_TF_RGB5A3 = 5,
  GX_TF_RGBA8 = 6,
  GX_TF_C4 = 8,
  GX_TF_C8 = 9,
  GX_TF_C14X2 = 10,
  GX_TF_CMPR = 14
};

enum { GX_TL_IA8, GX_TL_RGB565, GX_TL_RGB5A3 }; /* palette formats */

enum { /* texture coordinate generation */
  GX_TG_MTX3x4 = 0,
  GX_TG_MTX2x4 = 1,
  GX_TG_SRTG = 10,
  GX_TG_POS = 0,
  GX_TG_NRM = 1,
  GX_TG_TANGENT = 3,
  GX_TG_TEX0 = 4, /* to 11 */
  GX_TG_TEX7 = 11,
  GX_TG_TEXCOORD0 = 12, /* to 18 */
  GX_TG_TEXCOORD6 = 18,
  GX_TG_COLOR1 = 20
};

enum { GX_PERSPECTIVE, GX_ORTHOGRAPHIC };
enum { GX_NEVER, GX_LESS, GX_EQUAL, GX_LEQUAL, GX_GREATER, GX_NEQUAL, GX_GEQUAL, GX_ALWAYS }; /* compares */
enum { GX_AOP_AND, GX_AOP_OR, GX_AOP_XOR, GX_AOP_XNOR };
enum { GX_BM_NONE, GX_BM_BLEND, GX_BM_LOGIC, GX_BM_SUBTRACT };
enum { GX_BL_ZERO, GX_BL_ONE, GX_BL_SRCCLR, GX_BL_INVSRCCLR, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_BL_DSTALPHA,
       GX_BL_INVDSTALPHA };
#define GX_LO_SET 15
enum { GX_MODULATE, GX_DECAL, GX_BLEND, GX_REPLACE, GX_PASSCLR }; /* GXSetTevOp */
enum { /* TEV color inputs */
  GX_CC_CPREV, GX_CC_APREV, GX_CC_C0, GX_CC_A0, GX_CC_C1, GX_CC_A1, GX_CC_C2, GX_CC_A2,
  GX_CC_TEXC, GX_CC_TEXA, GX_CC_RASC, GX_CC_RASA, GX_CC_ONE, GX_CC_HALF, GX_CC_KONST, GX_CC_ZERO
};
enum { GX_CA_APREV, GX_CA_A0, GX_CA_A1, GX_CA_A2, GX_CA_TEXA, GX_CA_RASA, GX_CA_KONST, GX_CA_ZERO }; /* alpha inputs */
enum { GX_COLOR0, GX_COLOR1, GX_ALPHA0, GX_ALPHA1, GX_COLOR0A0, GX_COLOR1A1 }; /* lighting channels */
enum { GX_SRC_REG, GX_SRC_VTX };
#define GX_DF_CLAMP 2
#define GX_AF_NONE 2
#define GX_NULL 0xFF /* no texture coordinate, map or color */

#define GX_MTX3x4 0
#define GX_IDENTITY 60   /* texture matrix id */
#define GX_PTIDENTITY 125 /* post-transform matrix id */

typedef struct GX_TEX {
  void *image;
  ushort w, h;
  uchar fmt, wrap_s, wrap_t, min, mag, tlut;
  ushort pad;
} GX_TEX; /* what a GXTexObj holds here */

typedef struct GX_TLUT {
  void *data;
  ulong fmt;
  ulong num;
} GX_TLUT; /* what a GXTlutObj holds here */

typedef struct GX_LIGHT {
  ulong reserved[3];
  GXColor color;
  float a[3];
  float k[3];
  float pos[3];
  float dir[3];
} GX_LIGHT;

typedef struct GX_STAGE {
  uchar cin[4], ain[4];
  uchar cop, cbias, cscale, cclamp, cout;
  uchar aop, abias, ascale, aclamp, aout;
  uchar coord, map, chan;
  uchar kc, ka;
  uchar ras_swap, tex_swap;
} GX_STAGE;

typedef struct GX_CHAN {
  uchar enable, amb_src, mat_src, diff, attn;
  ulong mask;
} GX_CHAN; /* 0 color 0, 1 color 1, 2 alpha 0, 3 alpha 1 */

typedef struct GX_FMT {
  uchar cnt, type, frac;
} GX_FMT;

/* Everything a fragment shader depends on */
typedef struct GX_FRAG_KEY {
  uchar num_stages;
  uchar comp0, comp1, aop, ref0, ref1;
  uchar swap[4][4];
  GX_STAGE stage[MAX_STAGES];
} GX_FRAG_KEY;

typedef struct GX_STATE {
  uchar desc[GX_VA_MAX_ATTR];
  GX_FMT fmt[8][GX_VA_MAX_ATTR];
  struct {
    uchar *p;
    uchar stride;
  } array[GX_VA_MAX_ATTR];
  float mtx[MTX_ROWS][4]; /* position and texture matrices; ids are row numbers */
  float nrm[32][3];
  ulong cur_mtx;
  float proj[4][4];
  long proj_type; /* 0 perspective, 1 ortho */
  float vp[6];
  long sc[4];
  uchar cull, num_chans, num_gens;
  GX_CHAN chan[4];
  GXColor amb[2], mat[2];
  GX_LIGHT light[8];
  struct {
    uchar func, src, normalize;
    ulong mtx, pt_mtx;
  } gen[MAX_COORDS];
  GX_FRAG_KEY frag;
  long tev_reg[4][4];
  long tev_k[4][4];
  uchar blend, src, dst, logic;
  uchar color_update, alpha_update;
  uchar z_test, z_func, z_write;
  uchar line_width, point_size; /* in sixths of a pixel */
  GXColor clear;
} GX_STATE;

extern GX_STATE gx;

typedef struct GX_VTX {
  float pos[4];
  float col[2][4];
  float tex[MAX_COORDS][3];
} GX_VTX;

void gx_init_gl(void);
void gx_draw(GX_VTX *v, long n, long prim); /* prim as in GXBegin */
void gx_tex_load(const GX_TEX *t, long map);
const GX_TEX *gx_tex_bound(long map);
void gx_tlut_load(const GX_TLUT *t, ulong name);
void gx_tex_bind_all(ulong used);
unsigned gx_tex_copy_target(void *dest, long w, long h);
void gx_tex_copied(void *dest, ulong bytes, unsigned id);
ulong gx_tex_size(long w, long h, long fmt);
int gx_pack_init(void);
ulong gx_pack_load(const GX_TEX *t, ulong size, const uchar *pal);
void gx_pack_dump(const GX_TEX *t, ulong size, const uchar *pal, void *pixels, int stride); /* in pixels */
unsigned gx_program(const GX_FRAG_KEY *key);
void gx_efb_copy(void *dest, long l, long t, long w, long h, long dw, long dh, long fmt, int clear);

#endif
