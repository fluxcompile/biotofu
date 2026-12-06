#ifndef TYPES_H
#define TYPES_H

typedef unsigned char uchar;
typedef unsigned short ushort;
typedef unsigned long ulong;

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef unsigned long u32;
typedef float f32;
typedef double f64;

/* A static table declared before its definition. */
#ifdef PC_PORT
#define FWD_STATIC static
#else
#define FWD_STATIC extern
#endif

/* extern "C" around data in the console build; nothing on PC. */
#ifdef PC_PORT
#define BEGIN_C_DECLS
#define END_C_DECLS
#else
#define BEGIN_C_DECLS extern "C" {
#define END_C_DECLS }
#endif

/* A value whose bytes in memory are in big-endian order. */
#ifdef PC_PORT
#define BE16(x) ((u16)__builtin_bswap16((u16)(x)))
#define BE32(x) ((u32)__builtin_bswap32((u32)(x)))
#else
#define BE16(x) (x)
#define BE32(x) (x)
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif

#endif
