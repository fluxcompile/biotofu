#ifndef _ASSERT_H
#define _ASSERT_H
#ifdef NDEBUG
#define assert(cond) ((void)0)
#else
void __assert(const char *file, int line, const char *cond);
#define assert(cond) ((cond) ? (void)0 : __assert(__FILE__, __LINE__, #cond))
#endif
#endif
