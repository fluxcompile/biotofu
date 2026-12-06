/* Fragment shaders, one per texture environment setup. Values are integers from 0 to 255, as on the console. */

#include "gx/gx.h"
#include "platform/gl.h"
#include "platform/pc.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define MAX_PROGRAMS 256

static struct {
  GX_FRAG_KEY key;
  GLuint prog;
} cache[MAX_PROGRAMS];
static int num_cache;
static char src[0x10000];
static size_t src_len;
static const char *reg_name[4] = {"prev", "r0", "r1", "r2"};

static void emit(const char *fmt, ...) {
  va_list ap;

  va_start(ap, fmt);
  src_len += vsnprintf(src + src_len, sizeof(src) - src_len, fmt, ap);
  va_end(ap);
  if (src_len >= sizeof(src)) {
    pc_fatal("shader too long");
  }
}

/* Konst selection: 0 to 7 are eighths from 1 down, 12 to 15 k0 to k3, then their r, g, b and a. */
static const char *konst(int sel, int alpha) {
  static char buf[32];

  if (sel < 8) {
    sprintf(buf, alpha ? "%d" : "ivec3(%d)", (8 - sel) * 255 / 8);
  } else if (!alpha && sel >= 12 && sel < 16) {
    sprintf(buf, "k[%d].rgb", sel - 12);
  } else if (sel >= 16) {
    sprintf(buf, alpha ? "k[%d].%c" : "ivec3(k[%d].%c)", sel & 3, "rgba"[(sel - 16) >> 2 & 3]);
  } else {
    sprintf(buf, alpha ? "255" : "ivec3(255)");
  }
  return buf;
}

static const char *color_arg(int arg, const GX_STAGE *s) {
  static const char *tbl[16] = {"prev.rgb", "prev.aaa", "r0.rgb", "r0.aaa", "r1.rgb", "r1.aaa", "r2.rgb", "r2.aaa",
                                "t.rgb", "t.aaa", "ras.rgb", "ras.aaa", "ivec3(255)", "ivec3(128)", "", "ivec3(0)"};

  return arg == 14 ? konst(s->kc, 0) : tbl[arg & 15];
}

static const char *alpha_arg(int arg, const GX_STAGE *s) {
  static const char *tbl[8] = {"prev.a", "r0.a", "r1.a", "r2.a", "t.a", "ras.a", "", "0"};

  return arg == 6 ? konst(s->ka, 1) : tbl[arg & 7];
}

/* One half of a stage, from a, b, c and d to res: d plus or minus the blend of a and b, or a comparison adding c.
   ca and cb are the colors a and b, which the alpha half can compare as well. */
static void combine(int alpha, int op, int bias, int scale, int clamp) {
  static const char *cmp[4] = {"r", "r + %s.g * 256", "r + %s.g * 256 + %s.b * 65536", ""};
  const char *type = alpha ? "int" : "ivec3";
  const char *shift = scale == 1 ? "<< 1" : scale == 2 ? "<< 2" : "";

  if (op >= 8) {
    int w = (op - 8) >> 1;
    int eq = op & 1;

    if (w == 3 && alpha) {
      emit("  res = d + (a %s b ? c : 0);\n", eq ? "==" : ">");
    } else if (w == 3) {
      emit("  res = d + ivec3(%s(a, b)) * c;\n", eq ? "equal" : "greaterThan");
    } else {
      emit("  res = d + (ca.");
      emit(cmp[w], "ca", "ca");
      emit(" %s cb.", eq ? "==" : ">");
      emit(cmp[w], "cb", "cb");
      emit(" ? c : %s(0));\n", type);
    }
  } else {
    emit("  c += c >> 7;\n");
    emit("  res = (((a * (256 - c) + b * c) %s) + %d) >> 8;\n", shift, scale == 3 ? 0 : op ? 127 : 128);
    emit("  res = ((d %s) %s) %s res;\n", bias == 1 ? "+ 128" : bias == 2 ? "- 128" : "", shift, op ? "-" : "+");
    if (scale == 3) {
      emit("  res >>= 1;\n");
    }
  }
  emit("  res = clamp(res, %s);\n", clamp ? "0, 255" : "-1024, 1023");
}

static void compare(int comp, int ref) {
  static const char *rel[8] = {"", "<", "==", "<=", ">", "!=", ">=", ""};

  if (comp == GX_NEVER || comp == GX_ALWAYS) {
    emit(comp == GX_ALWAYS ? "true" : "false");
  } else {
    emit("(prev.a %s %d)", rel[comp], ref);
  }
}

static GLuint shader(GLenum type, const char *text) {
  GLuint s = glCreateShader(type);
  GLint ok;
  char log[1024];

  glShaderSource(s, 1, &text, NULL);
  glCompileShader(s);
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    glGetShaderInfoLog(s, sizeof(log), NULL, log);
    pc_fatal("shader: %s\n%s", log, text);
  }
  return s;
}

static GLuint vertex_shader(void) {
  static GLuint s;
  int i;

  if (!s) {
    src_len = 0;
    emit("#version 330 core\nin vec4 pos;\nin vec4 col0;\nin vec4 col1;\nout vec4 vcol0;\nout vec4 vcol1;\n");
    for (i = 0; i < MAX_COORDS; i++) {
      emit("in vec3 tex%d;\nout vec3 vtex%d;\n", i, i);
    }
    /* Depth arrives as -w (near) to 0 (far). */
    emit("void main() {\ngl_Position = vec4(pos.xy, pos.z * 2.0 + pos.w, pos.w);\nvcol0 = col0;\nvcol1 = col1;\n");
    for (i = 0; i < MAX_COORDS; i++) {
      emit("vtex%d = tex%d;\n", i, i);
    }
    emit("}\n");
    s = shader(GL_VERTEX_SHADER, src);
  }
  return s;
}

static void emit_stage(const GX_FRAG_KEY *k, const GX_STAGE *s) {
  const uchar *rs = k->swap[s->ras_swap & 3];
  const uchar *ts = k->swap[s->tex_swap & 3];

  emit("{\n");
  if (s->chan <= 5) {
    emit("  ivec4 ras = ivec4(vcol%d * 255.0 + 0.5);\n", s->chan & 1);
  } else {
    emit("  ivec4 ras = ivec4(0);\n");
  }
  if (s->map < MAX_MAPS && s->coord < MAX_COORDS) {
    emit("  ivec4 t = ivec4(texture(map%d, vtex%d.xy / vtex%d.z) * 255.0 + 0.5);\n", s->map, s->coord, s->coord);
  } else {
    emit("  ivec4 t = ivec4(255);\n");
  }
  emit("  ras = ras.%c%c%c%c;\n", "rgba"[rs[0]], "rgba"[rs[1]], "rgba"[rs[2]], "rgba"[rs[3]]);
  emit("  t = t.%c%c%c%c;\n", "rgba"[ts[0]], "rgba"[ts[1]], "rgba"[ts[2]], "rgba"[ts[3]]);
  emit("  ivec3 ca = %s & 255;\n", color_arg(s->cin[0], s));
  emit("  ivec3 cb = %s & 255;\n", color_arg(s->cin[1], s));
  emit("  ivec3 rgb;\n  int alpha;\n");
  emit("  {\n  ivec3 a = ca, b = cb, res;\n");
  emit("  ivec3 c = %s & 255;\n", color_arg(s->cin[2], s));
  emit("  ivec3 d = %s;\n", color_arg(s->cin[3], s));
  combine(0, s->cop, s->cbias, s->cscale, s->cclamp);
  emit("  rgb = res;\n  }\n  {\n  int res;\n");
  emit("  int a = %s & 255;\n", alpha_arg(s->ain[0], s));
  emit("  int b = %s & 255;\n", alpha_arg(s->ain[1], s));
  emit("  int c = %s & 255;\n", alpha_arg(s->ain[2], s));
  emit("  int d = %s;\n", alpha_arg(s->ain[3], s));
  combine(1, s->aop, s->abias, s->ascale, s->aclamp);
  emit("  alpha = res;\n  }\n");
  emit("  %s.rgb = rgb;\n  %s.a = alpha;\n}\n", reg_name[s->cout & 3], reg_name[s->aout & 3]);
}

static GLuint build(const GX_FRAG_KEY *k) {
  GLuint fs, prog;
  GLint ok;
  char log[1024];
  char name[8];
  int i;

  src_len = 0;
  emit("#version 330 core\nout vec4 frag;\nin vec4 vcol0;\nin vec4 vcol1;\nuniform ivec4 reg[4];\nuniform ivec4 k[4];\n");
  for (i = 0; i < MAX_COORDS; i++) {
    emit("in vec3 vtex%d;\nuniform sampler2D map%d;\n", i, i);
  }
  emit("void main() {\nivec4 prev = reg[0], r0 = reg[1], r1 = reg[2], r2 = reg[3];\n");
  for (i = 0; i < k->num_stages; i++) {
    emit_stage(k, &k->stage[i]);
  }
  emit("prev &= 255;\nif (!(");
  if (k->aop == 3) {
    emit("!(");
  }
  compare(k->comp0, k->ref0);
  emit(k->aop == 0 ? " && " : k->aop == 1 ? " || " : " ^^ ");
  compare(k->comp1, k->ref1);
  if (k->aop == 3) {
    emit(")");
  }
  emit(")) discard;\nfrag = vec4(prev) / 255.0;\n}\n");
  fs = shader(GL_FRAGMENT_SHADER, src);
  prog = glCreateProgram();
  glAttachShader(prog, vertex_shader());
  glAttachShader(prog, fs);
  glBindAttribLocation(prog, 0, "pos");
  glBindAttribLocation(prog, 1, "col0");
  glBindAttribLocation(prog, 2, "col1");
  for (i = 0; i < MAX_COORDS; i++) {
    sprintf(name, "tex%d", i);
    glBindAttribLocation(prog, 3 + i, name);
  }
  glLinkProgram(prog);
  glGetProgramiv(prog, GL_LINK_STATUS, &ok);
  if (!ok) {
    glGetProgramInfoLog(prog, sizeof(log), NULL, log);
    pc_fatal("shader link: %s", log);
  }
  glUseProgram(prog);
  for (i = 0; i < MAX_MAPS; i++) {
    sprintf(name, "map%d", i);
    glUniform1i(glGetUniformLocation(prog, name), i);
  }
  return prog;
}

GLuint gx_program(const GX_FRAG_KEY *state) {
  GX_FRAG_KEY key;
  int i;

  /* Stages that aren't used must not make a different key. */
  memset(&key, 0, sizeof(key));
  memcpy(&key, state, offsetof(GX_FRAG_KEY, stage) + state->num_stages * sizeof(GX_STAGE));
  for (i = 0; i < num_cache; i++) {
    if (memcmp(&cache[i].key, &key, sizeof(key)) == 0) {
      return cache[i].prog;
    }
  }
  if (num_cache == MAX_PROGRAMS) {
    pc_fatal("too many shaders");
  }
  cache[num_cache].key = key;
  cache[num_cache].prog = build(&key);
  return cache[num_cache++].prog;
}
