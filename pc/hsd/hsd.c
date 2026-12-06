/* The library calls the game makes outside the controller code: start-up, the 2D camera of the debug display, and the
   render state. State goes straight to GX, nothing is cached here. The memory and performance reports are dummies. */

#include "gx/gx.h"
#include "gx_func.h"
#include "platform/pc.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The camera of the debug display */
typedef struct HSD_CLASS_INFO {
  uchar unk0[0x30];
  void (*release)(void *o);
  void (*destroy)(void *o);
} HSD_CLASS_INFO;

typedef struct HSD_COBJ {
  HSD_CLASS_INFO *class_info; /* the game reads these two */
  ushort ref_count;
  long proj_type; /* 1 perspective, 2 frustum, 3 ortho */
  float vp[4];    /* left, right, top, bottom */
  ushort sc[4];
  Vec eye, at;
  float near, far;
  float top, bottom, left, right;
  float fov, aspect;
} HSD_COBJ;

extern VI_DATA HSD_VIData;
uchar HSD_PadGetRawQueueCount_lib(void);
static void cobj_release(void *o);

static HSD_COBJ *current;
static HSD_CLASS_INFO cobj_class = {{0}, cobj_release, free};

/* Start-up */
void HSD_SetInitParameter(long param, ...) {
  va_list ap;

  va_start(ap, param);
  if (param == 4) { /* render mode */
    HSD_VIData.rmode = *va_arg(ap, GXRenderModeObj *);
  }
  va_end(ap);
}

void *HSD_AllocateXFB(long num, GXRenderModeObj *rmode) {
  static void *xfb[4]; /* display buffers live in the window system; the game only copies the first pointer */

  return xfb;
}

void *HSD_AllocateFifo(ulong size) {
  return calloc(1, 64);
}

void HSD_GXSetFifoObj(void *fifo) {
}

void HSD_InitComponent(void) {
  HSD_VIData.clear_z = 0xFFFFFF;
  HSD_VIData.update_clr = 1;
}

void HSD_ZListSetSortMode(long a, long b) {
}

void HSD_StartRender(long pass) {
}

void HSD_Init_803755A8(void) {
}

/* Camera of the debug display */
static void cobj_release(void *o) {
}

HSD_COBJ *HSD_CObjAlloc(void) {
  HSD_COBJ *c = calloc(1, sizeof(*c));

  c->class_info = &cobj_class;
  c->vp[1] = 640.0f;
  c->vp[3] = 480.0f;
  c->sc[1] = 640;
  c->sc[3] = 480;
  c->eye.z = 1.0f;
  c->fov = 45.0f; /* only for a perspective camera, which the game does not set up */
  c->aspect = 4.0f / 3.0f;
  c->near = 0.1f;
  c->far = 32768.0f;
  c->proj_type = 3;
  return c;
}

void HSD_CObjSetFlags(HSD_COBJ *c, ulong f) {
}

void HSD_CObjSetProjectionType(HSD_COBJ *c, long t) {
  c->proj_type = t;
}

void HSD_CObjGetViewportf(HSD_COBJ *c, float *vp) {
  memcpy(vp, c->vp, sizeof(c->vp));
}

void HSD_CObjGetScissor(HSD_COBJ *c, ushort *sc) {
  memcpy(sc, c->sc, sizeof(c->sc));
}

void HSD_CObjSetViewportfx4(HSD_COBJ *c, float l, float r, float t, float b) {
  c->vp[0] = l;
  c->vp[1] = r;
  c->vp[2] = t;
  c->vp[3] = b;
}

void HSD_CObjSetScissorx4(HSD_COBJ *c, ushort l, ushort r, ushort t, ushort b) {
  c->sc[0] = l;
  c->sc[1] = r;
  c->sc[2] = t;
  c->sc[3] = b;
}

void HSD_CObjSetEyePosition(HSD_COBJ *c, Vec *v) {
  c->eye = *v;
}

void HSD_CObjSetInterest(HSD_COBJ *c, Vec *v) {
  c->at = *v;
}

void HSD_CObjSetRoll(HSD_COBJ *c, float r) {
}

void HSD_CObjSetNear(HSD_COBJ *c, float n) {
  c->near = n;
}

void HSD_CObjSetFar(HSD_COBJ *c, float f) {
  c->far = f;
}

void HSD_CObjSetOrtho(HSD_COBJ *c, float t, float b, float l, float r) {
  c->top = t;
  c->bottom = b;
  c->left = l;
  c->right = r;
}

HSD_COBJ *HSD_CObjGetCurrent(void) {
  return current;
}

void HSD_CObjGetViewingMtx(HSD_COBJ *c, Mtx m) {
  Vec up = {0.0f, 1.0f, 0.0f};

  C_MTXLookAt(m, &c->eye, &up, &c->at);
}

long HSD_CObjSetCurrent(HSD_COBJ *c) {
  Mtx44 p;

  current = c;
  if (!c) {
    return 0;
  }
  GXSetViewport(c->vp[0], c->vp[2], c->vp[1] - c->vp[0], c->vp[3] - c->vp[2], 0.0f, 1.0f);
  GXSetScissor(c->sc[0], c->sc[2], c->sc[1] - c->sc[0], c->sc[3] - c->sc[2]);
  if (c->proj_type == 3) {
    C_MTXOrtho(p, c->top, c->bottom, c->left, c->right, c->near, c->far);
    GXSetProjection(p, GX_ORTHOGRAPHIC);
  } else {
    C_MTXPerspective(p, c->fov, c->aspect, c->near, c->far);
    GXSetProjection(p, GX_PERSPECTIVE);
  }
  return 1;
}

void HSD_CObjEndCurrent(void) {
  current = NULL;
}

/* Render state */
void HSD_StateInvalidate(long what) {
}

void HSD_StateSetLineWidth(uchar width, long ofs) {
  GXSetLineWidth(width, ofs);
}

void HSD_StateSetPointSize(uchar size, long ofs) {
  GXSetPointSize(size, ofs);
}

void HSD_ClearVtxDesc(void) {
  GXClearVtxDesc();
}

/* Bits: 2 vertex color, 0x08000000 always pass Z, 0x20000000 no Z write, 0x40000000 blend. */
void HSD_SetupRenderMode(ulong mode) {
  GXSetNumTevStages(1);
  GXSetNumTexGens(0);
  GXSetTevOrder(0, GX_NULL, GX_NULL, GX_COLOR0A0);
  GXSetTevOp(0, GX_PASSCLR);
  GXSetColorUpdate(1);
  GXSetAlphaUpdate(0);
  GXSetBlendMode(mode & 0x40000000 ? GX_BM_BLEND : GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
  GXSetZMode(1, mode & 0x08000000 ? GX_ALWAYS : GX_LEQUAL, !(mode & 0x20000000));
  if ((mode & 0x60000000) == 0x40000000) {
    GXSetZCompLoc(0);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_GREATER, 0);
  } else {
    GXSetZCompLoc(1);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
  }
  GXSetNumChans(1);
  GXSetChanCtrl(GX_COLOR0A0, 0, GX_SRC_REG, mode & 2 ? GX_SRC_VTX : GX_SRC_REG, 0, GX_DF_CLAMP, GX_AF_NONE);
}

/* Heap and reports */
void *HSD_GetHeap(void) {
  return NULL;
}

/* Sizes for the debug display: the arena, heaps and ARAM as the console has them. */
void *HSD_GetMemReport(void) {
  static ulong report[5] = {0x1800000, 0x100000, 0x12C000, 0x40000, 0x1000000};

  return report;
}

void HSD_LeakCheck(long a) {}
void hsdDumpClassStat(long a, long b, long c) {}
void HSD_ObjGetHeapInfo(ulong *size, ulong *remain) { *size = *remain = 0; }
ulong HSD_ObjAllocGetTotalSize(void) { return 0; }
ulong HSD_ObjAllocGetUsedSize(void) { return 0; }
ulong HSD_ObjAllocGetFreeSize(void) { return 0; }
ulong HSD_ObjGetHeapRemain(void) { return 0; }
void HSD_ObjDumpStat(void) {}

void HSD_PerfInitStat(void) {}
void HSD_PerfSetStartTime(void) {}
void HSD_PerfSetCPUTime(void) {}
void HSD_PerfSetDrawTime(void) {}
void HSD_PerfSetTotalTime(void) {}
void HSD_DebugPerfSetDisp(long a, long b, long c) {}
void HSD_DebugPerfGetItems(void) {}
void HSD_DebugPerfUpdate(void) {}
void HSD_DebugDispAddFunc(void (*f)(void)) {}
void HSD_DebugDispRemoveFunc(void (*f)(void)) {}
void HSD_DebugDispDraw(void) {}

/* The game waits for a frame by asking for the number of queued pad reads. */
long HSD_PadGetRawQueueCount(void) {
  uchar n;

  pc_poll();
  n = HSD_PadGetRawQueueCount_lib();
  if (n == 0) {
    pc_idle();
    n = HSD_PadGetRawQueueCount_lib();
  }
  return n;
}
