#ifndef COMMON_INLINE_H
#define COMMON_INLINE_H

double __frsqrte(double);

#ifdef PC_PORT
static
#else
extern
#endif
inline float sqrtf(float x) {
  static const double _half = .5;
  static const double _three = 3.0;
  volatile float y;
  if (x > 0.0f) {
    double guess = __frsqrte((double)x);
    guess = _half * guess * (_three - guess * guess * x);
    guess = _half * guess * (_three - guess * guess * x);
    guess = _half * guess * (_three - guess * guess * x);
    y = (float)(x * guess);
    return y;
  }
  return x;
}

/* An inline helper with an initialized static. */
#ifdef PC_PORT
static
#endif
inline long Common_inline(long i) {
  static long Tbl[2] = { 0, 1 };
  return Tbl[i];
}

#endif
