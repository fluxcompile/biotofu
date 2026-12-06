/* Drawing: turns the state into OpenGL calls. Everything is drawn into a framebuffer of
   640x480 pixels, or a multiple of it (--scale). */

#include "gx/gx.h"
#include "platform/gl.h"
#include "platform/pc.h"
#include "hsd_func.h"

#include <stdio.h>
#include <string.h>

#define MAX_VTX 0x8000

int pc_scale;
static GLuint efb, efb_color, efb_depth, copy_fbo, vao, vbo;
static GX_VTX tri[MAX_VTX * 3 + 6];
unsigned pc_trace_at;

static void attr(int n, int size, size_t ofs) {
  glEnableVertexAttribArray(n);
  glVertexAttribPointer(n, size, GL_FLOAT, 0, sizeof(GX_VTX), (void *)ofs);
}

void gx_init_gl(void) {
  int have_pack, i;

  if (efb) {
    return;
  }
  pc_video_init();
  have_pack = gx_pack_init() > 0;
  if (!pc_scale) {
    pc_scale = have_pack ? 2 : 1;
  }
  glGenTextures(1, &efb_color);
  glBindTexture(GL_TEXTURE_2D, efb_color);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, EFB_W * pc_scale, EFB_H * pc_scale, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
  glGenTextures(1, &efb_depth);
  glBindTexture(GL_TEXTURE_2D, efb_depth);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, EFB_W * pc_scale, EFB_H * pc_scale, 0, GL_DEPTH_COMPONENT,
               GL_UNSIGNED_INT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
  glGenFramebuffers(1, &efb);
  glBindFramebuffer(GL_FRAMEBUFFER, efb);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, efb_color, 0);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, efb_depth, 0);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    pc_fatal("framebuffer is not complete");
  }
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glGenFramebuffers(1, &copy_fbo);
  glGenVertexArrays(1, &vao);
  glBindVertexArray(vao);
  glGenBuffers(1, &vbo);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  attr(0, 4, offsetof(GX_VTX, pos));
  attr(1, 4, offsetof(GX_VTX, col));
  attr(2, 4, offsetof(GX_VTX, col) + 16);
  for (i = 0; i < MAX_COORDS; i++) {
    attr(3 + i, 3, offsetof(GX_VTX, tex) + i * 12);
  }
}

/* Scissor for a rectangle of the console's picture, which counts from the top */
static void scissor(long l, long t, long w, long h) {
  glEnable(GL_SCISSOR_TEST);
  glScissor(l * pc_scale, (EFB_H - t - h) * pc_scale, w * pc_scale, h * pc_scale);
}

static void set_state(long prim) {
  static const GLenum cmp[8] = {GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS};
  static const GLenum fsrc[8] = {GL_ZERO, GL_ONE, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA,
                                 GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA};
  static const GLenum fdst[8] = {GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA,
                                 GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA};
  static const GLenum logic[16] = {GL_CLEAR, GL_AND, GL_AND_REVERSE, GL_COPY, GL_AND_INVERTED, GL_NOOP, GL_XOR, GL_OR,
                                   GL_NOR, GL_EQUIV, GL_INVERT, GL_OR_REVERSE, GL_COPY_INVERTED, GL_OR_INVERTED,
                                   GL_NAND, GL_SET};

  glBindFramebuffer(GL_FRAMEBUFFER, efb);
  glViewport(gx.vp[0] * pc_scale, (EFB_H - (gx.vp[1] + gx.vp[3])) * pc_scale, gx.vp[2] * pc_scale,
             gx.vp[3] * pc_scale);
  glDepthRange(gx.vp[4], gx.vp[5]);
  scissor(gx.sc[0], gx.sc[1], gx.sc[2], gx.sc[3]);
  /* The 2D code draws at the far plane itself, where rounding would clip it. */
  if (gx.proj_type == GX_ORTHOGRAPHIC) {
    glEnable(GL_DEPTH_CLAMP);
  } else {
    glDisable(GL_DEPTH_CLAMP);
  }
  if (gx.cull == 0 || prim >= GX_LINES) { /* lines and points have no back */
    glDisable(GL_CULL_FACE);
  } else {
    glEnable(GL_CULL_FACE);
    glFrontFace(GL_CW);
    glCullFace(gx.cull == 1 ? GL_FRONT : gx.cull == 2 ? GL_BACK : GL_FRONT_AND_BACK);
  }
  if (gx.z_test) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(cmp[gx.z_func & 7]);
    glDepthMask(gx.z_write);
  } else {
    glDisable(GL_DEPTH_TEST);
  }
  glColorMask(gx.color_update, gx.color_update, gx.color_update, 0); /* the picture has no alpha: it stays 1 */
  glDisable(GL_BLEND);
  glDisable(GL_COLOR_LOGIC_OP);
  switch (gx.blend) {
  case GX_BM_BLEND:
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(fsrc[gx.src & 7], fdst[gx.dst & 7]);
    break;
  case GX_BM_LOGIC:
    glEnable(GL_COLOR_LOGIC_OP);
    glLogicOp(logic[gx.logic & 15]);
    break;
  case GX_BM_SUBTRACT: /* what is there, minus the new color */
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
    glBlendFunc(GL_ONE, GL_ONE);
    break;
  }
}

/* Moves a vertex on the screen by pixels. */
static GX_VTX shifted(const GX_VTX *v, float dx, float dy) {
  GX_VTX r = *v;

  r.pos[0] += dx * 2.0f / gx.vp[2] * r.pos[3];
  r.pos[1] -= dy * 2.0f / gx.vp[3] * r.pos[3];
  return r;
}

static GX_VTX *quad(GX_VTX *d, const GX_VTX *a, const GX_VTX *b, const GX_VTX *c, const GX_VTX *e) {
  d[0] = *a;
  d[1] = *b;
  d[2] = *c;
  d[3] = *a;
  d[4] = *c;
  d[5] = *e;
  return d + 6;
}

static GX_VTX *line(GX_VTX *d, const GX_VTX *a, const GX_VTX *b) {
  float w = gx.line_width / 12.0f;
  float dx = (b->pos[0] / b->pos[3] - a->pos[0] / a->pos[3]) * gx.vp[2];
  float dy = (b->pos[1] / b->pos[3] - a->pos[1] / a->pos[3]) * gx.vp[3];
  GX_VTX q[4];

  /* Widened across the longer direction, as the console does. */
  if (dx * dx > dy * dy) {
    dx = 0.0f;
    dy = w;
  } else {
    dx = w;
    dy = 0.0f;
  }
  q[0] = shifted(a, -dx, -dy);
  q[1] = shifted(b, -dx, -dy);
  q[2] = shifted(b, dx, dy);
  q[3] = shifted(a, dx, dy);
  return quad(d, &q[0], &q[1], &q[2], &q[3]);
}

static GX_VTX *point(GX_VTX *d, const GX_VTX *a) {
  float w = gx.point_size / 12.0f;
  GX_VTX q[4] = {shifted(a, -w, -w), shifted(a, w, -w), shifted(a, w, w), shifted(a, -w, w)};

  return quad(d, &q[0], &q[1], &q[2], &q[3]);
}

/* Everything becomes triangles. */
static GX_VTX *triangles(GX_VTX *d, const GX_VTX *v, long n, long prim) {
  long i;

  switch (prim) {
  case GX_QUADS:
  case GX_QUADS2:
    for (i = 0; i + 3 < n; i += 4) {
      d = quad(d, &v[i], &v[i + 1], &v[i + 2], &v[i + 3]);
    }
    break;
  case GX_TRIANGLES:
    memcpy(d, v, n / 3 * 3 * sizeof(*v));
    d += n / 3 * 3;
    break;
  case GX_TRIANGLESTRIP:
    for (i = 0; i + 2 < n; i++) {
      *d++ = v[i];
      *d++ = v[i + 1 + (i & 1)];
      *d++ = v[i + 2 - (i & 1)];
    }
    break;
  case GX_TRIANGLEFAN:
    for (i = 1; i + 1 < n; i++) {
      *d++ = v[0];
      *d++ = v[i];
      *d++ = v[i + 1];
    }
    break;
  case GX_LINES:
    for (i = 0; i + 1 < n; i += 2) {
      d = line(d, &v[i], &v[i + 1]);
    }
    break;
  case GX_LINESTRIP:
    for (i = 0; i + 1 < n; i++) {
      d = line(d, &v[i], &v[i + 1]);
    }
    break;
  case GX_POINTS:
    for (i = 0; i < n; i++) {
      d = point(d, &v[i]);
    }
    break;
  default:
    pc_fatal("primitive %lx", prim);
  }
  return d;
}

static void trace(const GX_VTX *v, long n, long prim, ulong used) {
  const GX_TEX *t = gx_tex_bound(0);
  long i;

  printf("draw %lx n %ld stages %d chans %d gens %d blend %d %d %d z %d %d %d proj %ld cull %d cmp %d/%d aop %d %d/%d cu %d", prim, n,
         gx.frag.num_stages, gx.num_chans, gx.num_gens, gx.blend, gx.src, gx.dst, gx.z_test, gx.z_func, gx.z_write,
         gx.proj_type, gx.cull, gx.frag.comp0, gx.frag.ref0, gx.frag.aop, gx.frag.comp1, gx.frag.ref1, gx.color_update);
  if (used & 1) {
    printf(" tex %p %dx%d fmt %d", t->image, t->w, t->h, t->fmt);
  }
  printf("\n  scissor %ld %ld %ld %ld\n", gx.sc[0], gx.sc[1], gx.sc[2], gx.sc[3]);
  for (i = 0; i < n && i < 4; i++) {
    printf("  %.3f %.3f %.3f %.3f  col %.2f %.2f %.2f %.2f  uv %.3f %.3f\n", v[i].pos[0], v[i].pos[1], v[i].pos[2],
           v[i].pos[3], v[i].col[0][0], v[i].col[0][1], v[i].col[0][2], v[i].col[0][3], v[i].tex[0][0], v[i].tex[0][1]);
  }
}

void gx_draw(GX_VTX *v, long n, long prim) {
  ulong used = 0;
  GLuint prog;
  GX_VTX *end;
  long i;

  /* Each point and each line of a strip becomes two triangles: up to six vertices for one. */
  if (n > (prim >= GX_LINESTRIP ? MAX_VTX / 2 : MAX_VTX)) {
    pc_fatal("too many vertices: %ld", n);
  }
  end = triangles(tri, v, n, prim);
  if (end == tri) {
    return;
  }
  for (i = 0; i < gx.frag.num_stages; i++) {
    if (gx.frag.stage[i].map < MAX_MAPS) {
      used |= 1 << gx.frag.stage[i].map;
    }
  }
  if (pc_trace_at && pc_retrace == pc_trace_at) {
    trace(v, n, prim, used);
    fflush(stdout);
  }
  set_state(prim);
  prog = gx_program(&gx.frag);
  gx_tex_bind_all(used);
  glUseProgram(prog);
  glUniform4iv(glGetUniformLocation(prog, "reg"), 4, (GLint *)gx.tev_reg);
  glUniform4iv(glGetUniformLocation(prog, "k"), 4, (GLint *)gx.tev_k);
  glBufferData(GL_ARRAY_BUFFER, (end - tri) * sizeof(*tri), tri, GL_STREAM_DRAW);
  glDrawArrays(GL_TRIANGLES, 0, end - tri);
}

static void clear(GXColor c, long l, long t, long w, long h) {
  glBindFramebuffer(GL_FRAMEBUFFER, efb);
  scissor(l, t, w, h);
  glColorMask(1, 1, 1, 1);
  glDepthMask(1);
  glClearColor(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

/* Copies part of the picture into a texture that stands in for the memory at dest. */
void gx_efb_copy(void *dest, long l, long t, long w, long h, long dw, long dh, long fmt, int clear_after) {
  GLuint id = gx_tex_copy_target(dest, dw, dh);

  glDisable(GL_SCISSOR_TEST);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, efb);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, copy_fbo);
  glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, id, 0);
  glColorMask(1, 1, 1, 1);
  /* Textures have their first row at the top. */
  glBlitFramebuffer(l * pc_scale, (EFB_H - t - h) * pc_scale, (l + w) * pc_scale, (EFB_H - t) * pc_scale, 0,
                    dh * pc_scale, dw * pc_scale, 0, GL_COLOR_BUFFER_BIT, w == dw && h == dh ? GL_NEAREST : GL_LINEAR);
  gx_tex_copied(dest, gx_tex_size(dw, dh, fmt), id);
  if (clear_after) {
    clear(gx.clear, l, t, w, h);
  }
}

void gx_present(int clear_after) {
  pc_video_present(efb, pc_scale, pc_black);
  if (clear_after) {
    clear(HSD_VIData.clear_clr, 0, 0, EFB_W, EFB_H);
  }
}
