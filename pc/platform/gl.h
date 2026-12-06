#ifndef PC_GL_H
#define PC_GL_H

/* OpenGL 1.1 comes from opengl32; the rest is looked up by video.c. */

#include <SDL3/SDL_opengl.h>

/* SDL_opengl.h declares these as functions. */
#define glActiveTexture pc_glActiveTexture
#define glBlendEquation pc_glBlendEquation
#define glCompressedTexImage2D pc_glCompressedTexImage2D

#define GL_FUNCS                                           \
  X(PFNGLACTIVETEXTUREPROC, glActiveTexture)              \
  X(PFNGLGENBUFFERSPROC, glGenBuffers)                     \
  X(PFNGLBINDBUFFERPROC, glBindBuffer)                     \
  X(PFNGLBUFFERDATAPROC, glBufferData)                     \
  X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)           \
  X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)           \
  X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
  X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)   \
  X(PFNGLCREATESHADERPROC, glCreateShader)                 \
  X(PFNGLSHADERSOURCEPROC, glShaderSource)                 \
  X(PFNGLCOMPILESHADERPROC, glCompileShader)               \
  X(PFNGLGETSHADERIVPROC, glGetShaderiv)                   \
  X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)         \
  X(PFNGLCREATEPROGRAMPROC, glCreateProgram)               \
  X(PFNGLATTACHSHADERPROC, glAttachShader)                 \
  X(PFNGLLINKPROGRAMPROC, glLinkProgram)                   \
  X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                 \
  X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)       \
  X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation)     \
  X(PFNGLUSEPROGRAMPROC, glUseProgram)                     \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)     \
  X(PFNGLUNIFORM1IPROC, glUniform1i)                       \
  X(PFNGLUNIFORM4IVPROC, glUniform4iv)                     \
  X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)           \
  X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)           \
  X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
  X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
  X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer)           \
  X(PFNGLBLENDEQUATIONPROC, glBlendEquation)              \
  X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate)       \
  X(PFNGLGENSAMPLERSPROC, glGenSamplers)                   \
  X(PFNGLBINDSAMPLERPROC, glBindSampler)                   \
  X(PFNGLSAMPLERPARAMETERIPROC, glSamplerParameteri)       \
  X(PFNGLCOMPRESSEDTEXIMAGE2DPROC, glCompressedTexImage2D)

#define X(type, name) extern type name;
GL_FUNCS
#undef X

#endif
