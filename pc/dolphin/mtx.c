/* Matrix and vector library. */

#include "gx_types.h"

#include <math.h>
#include <string.h>

void PSMTXIdentity(Mtx m) {
  memset(m, 0, sizeof(Mtx));
  m[0][0] = m[1][1] = m[2][2] = 1.0f;
}

void PSMTXCopy(Mtx src, Mtx dst) {
  memmove(dst, src, sizeof(Mtx));
}

void PSMTXConcat(Mtx a, Mtx b, Mtx ab) {
  Mtx r;
  int i, j;

  for (i = 0; i < 3; i++) {
    for (j = 0; j < 4; j++) {
      r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + (j == 3 ? a[i][3] : 0.0f);
    }
  }
  memcpy(ab, r, sizeof(Mtx));
}

void PSMTXTranspose(Mtx src, Mtx dst) {
  Mtx r;
  int i, j;

  for (i = 0; i < 3; i++) {
    for (j = 0; j < 3; j++) {
      r[i][j] = src[j][i];
    }
    r[i][3] = 0.0f;
  }
  memcpy(dst, r, sizeof(Mtx));
}

ulong PSMTXInverse(Mtx s, Mtx inv) {
  Mtx r;
  float det;
  int i;

  det = s[0][0] * s[1][1] * s[2][2] + s[0][1] * s[1][2] * s[2][0] + s[0][2] * s[1][0] * s[2][1] -
        s[2][0] * s[1][1] * s[0][2] - s[1][0] * s[0][1] * s[2][2] - s[0][0] * s[2][1] * s[1][2];
  if (det == 0.0f) {
    return 0;
  }
  det = 1.0f / det;
  r[0][0] = (s[1][1] * s[2][2] - s[2][1] * s[1][2]) * det;
  r[0][1] = -(s[0][1] * s[2][2] - s[2][1] * s[0][2]) * det;
  r[0][2] = (s[0][1] * s[1][2] - s[1][1] * s[0][2]) * det;
  r[1][0] = -(s[1][0] * s[2][2] - s[2][0] * s[1][2]) * det;
  r[1][1] = (s[0][0] * s[2][2] - s[2][0] * s[0][2]) * det;
  r[1][2] = -(s[0][0] * s[1][2] - s[1][0] * s[0][2]) * det;
  r[2][0] = (s[1][0] * s[2][1] - s[2][0] * s[1][1]) * det;
  r[2][1] = -(s[0][0] * s[2][1] - s[2][0] * s[0][1]) * det;
  r[2][2] = (s[0][0] * s[1][1] - s[1][0] * s[0][1]) * det;
  for (i = 0; i < 3; i++) {
    r[i][3] = -r[i][0] * s[0][3] - r[i][1] * s[1][3] - r[i][2] * s[2][3];
  }
  memcpy(inv, r, sizeof(Mtx));
  return 1;
}

void PSMTXTrans(Mtx m, float x, float y, float z) {
  PSMTXIdentity(m);
  m[0][3] = x;
  m[1][3] = y;
  m[2][3] = z;
}

void PSMTXScale(Mtx m, float x, float y, float z) {
  memset(m, 0, sizeof(Mtx));
  m[0][0] = x;
  m[1][1] = y;
  m[2][2] = z;
}

void MTXRotRad(Mtx m, char axis, float rad) {
  float s = sinf(rad);
  float c = cosf(rad);

  PSMTXIdentity(m);
  switch (axis | 0x20) {
  case 'x':
    m[1][1] = m[2][2] = c;
    m[1][2] = -s;
    m[2][1] = s;
    break;
  case 'y':
    m[0][0] = m[2][2] = c;
    m[0][2] = s;
    m[2][0] = -s;
    break;
  case 'z':
    m[0][0] = m[1][1] = c;
    m[0][1] = -s;
    m[1][0] = s;
    break;
  }
}

void PSMTXMultVec(Mtx m, Vec *src, Vec *dst) {
  Vec v = *src;

  dst->x = m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z + m[0][3];
  dst->y = m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z + m[1][3];
  dst->z = m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z + m[2][3];
}

void PSMTXMultVecSR(Mtx m, Vec *src, Vec *dst) {
  Vec v = *src;

  dst->x = m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z;
  dst->y = m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z;
  dst->z = m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z;
}

void PSVECAdd(Vec *a, Vec *b, Vec *ab) {
  ab->x = a->x + b->x;
  ab->y = a->y + b->y;
  ab->z = a->z + b->z;
}

void PSVECSubtract(Vec *a, Vec *b, Vec *ab) {
  ab->x = a->x - b->x;
  ab->y = a->y - b->y;
  ab->z = a->z - b->z;
}

void PSVECScale(Vec *src, Vec *dst, float s) {
  dst->x = src->x * s;
  dst->y = src->y * s;
  dst->z = src->z * s;
}

float PSVECMag(Vec *v) {
  return sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

void PSVECNormalize(Vec *src, Vec *dst) {
  float n = PSVECMag(src);

  PSVECScale(src, dst, n > 0.0f ? 1.0f / n : 0.0f);
}

void PSVECCrossProduct(Vec *a, Vec *b, Vec *ab) {
  Vec r;

  r.x = a->y * b->z - a->z * b->y;
  r.y = a->z * b->x - a->x * b->z;
  r.z = a->x * b->y - a->y * b->x;
  *ab = r;
}

float PSVECDotProduct(Vec *a, Vec *b) {
  return a->x * b->x + a->y * b->y + a->z * b->z;
}

float PSVECDistance(Vec *a, Vec *b) {
  Vec d;

  PSVECSubtract(a, b, &d);
  return PSVECMag(&d);
}

void C_MTXLookAt(Mtx m, Vec *pos, Vec *up, Vec *target) {
  Vec look, right, u;

  PSVECSubtract(pos, target, &look);
  PSVECNormalize(&look, &look);
  PSVECCrossProduct(up, &look, &right);
  PSVECNormalize(&right, &right);
  PSVECCrossProduct(&look, &right, &u);
  m[0][0] = right.x;
  m[0][1] = right.y;
  m[0][2] = right.z;
  m[0][3] = -PSVECDotProduct(pos, &right);
  m[1][0] = u.x;
  m[1][1] = u.y;
  m[1][2] = u.z;
  m[1][3] = -PSVECDotProduct(pos, &u);
  m[2][0] = look.x;
  m[2][1] = look.y;
  m[2][2] = look.z;
  m[2][3] = -PSVECDotProduct(pos, &look);
}

/* Depth goes from -w at the near plane to 0 at the far plane. */
void C_MTXOrtho(Mtx44 m, float t, float b, float l, float r, float n, float f) {
  memset(m, 0, sizeof(Mtx44));
  m[0][0] = 2.0f / (r - l);
  m[0][3] = -(r + l) / (r - l);
  m[1][1] = 2.0f / (t - b);
  m[1][3] = -(t + b) / (t - b);
  m[2][2] = -1.0f / (f - n);
  m[2][3] = -f / (f - n);
  m[3][3] = 1.0f;
}

void C_MTXPerspective(Mtx44 m, float fovy, float aspect, float n, float f) {
  float cot = 1.0f / tanf(fovy * 0.5f * 0.017453293f);

  memset(m, 0, sizeof(Mtx44));
  m[0][0] = cot / aspect;
  m[1][1] = cot;
  m[2][2] = -n / (f - n);
  m[2][3] = -(f * n) / (f - n);
  m[3][2] = -1.0f;
}
