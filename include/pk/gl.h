// pk/gl.h - the OpenGL ES 3.0 functions the library uses, loaded at run time through SDL.
//
// Loading the functions ourselves (instead of linking libGLESv2) lets the same code run on a
// Raspberry Pi (OpenGL ES 3.1 through Mesa's V3D driver) and on a Windows or Linux desktop, where
// the driver hands out either an OpenGL ES context or, failing that, a desktop OpenGL 3.3 one.
// The Khronos header gives the types and function-pointer typedefs only (GL_GLES_PROTOTYPES 0).
#pragma once

#define GL_GLES_PROTOTYPES 0
#include <GLES3/gl3.h>

// X(name, TYPE) for every function: declares a pointer called exactly like the GL function.
#define PK_GL_FUNCTIONS(X)                                                        \
    X(glActiveTexture, PFNGLACTIVETEXTUREPROC)                                    \
    X(glAttachShader, PFNGLATTACHSHADERPROC)                                      \
    X(glBindAttribLocation, PFNGLBINDATTRIBLOCATIONPROC)                          \
    X(glBindBuffer, PFNGLBINDBUFFERPROC)                                          \
    X(glBindFramebuffer, PFNGLBINDFRAMEBUFFERPROC)                                \
    X(glBindRenderbuffer, PFNGLBINDRENDERBUFFERPROC)                              \
    X(glBindTexture, PFNGLBINDTEXTUREPROC)                                        \
    X(glBindVertexArray, PFNGLBINDVERTEXARRAYPROC)                                \
    X(glBlendFuncSeparate, PFNGLBLENDFUNCSEPARATEPROC)                            \
    X(glBlitFramebuffer, PFNGLBLITFRAMEBUFFERPROC)                                \
    X(glBufferData, PFNGLBUFFERDATAPROC)                                          \
    X(glCheckFramebufferStatus, PFNGLCHECKFRAMEBUFFERSTATUSPROC)                  \
    X(glClear, PFNGLCLEARPROC)                                                    \
    X(glClearColor, PFNGLCLEARCOLORPROC)                                          \
    X(glCompileShader, PFNGLCOMPILESHADERPROC)                                    \
    X(glCreateProgram, PFNGLCREATEPROGRAMPROC)                                    \
    X(glCreateShader, PFNGLCREATESHADERPROC)                                      \
    X(glDeleteBuffers, PFNGLDELETEBUFFERSPROC)                                    \
    X(glDeleteFramebuffers, PFNGLDELETEFRAMEBUFFERSPROC)                          \
    X(glDeleteProgram, PFNGLDELETEPROGRAMPROC)                                    \
    X(glDeleteRenderbuffers, PFNGLDELETERENDERBUFFERSPROC)                        \
    X(glDeleteShader, PFNGLDELETESHADERPROC)                                      \
    X(glDeleteTextures, PFNGLDELETETEXTURESPROC)                                  \
    X(glDeleteVertexArrays, PFNGLDELETEVERTEXARRAYSPROC)                          \
    X(glDisable, PFNGLDISABLEPROC)                                                \
    X(glDrawArrays, PFNGLDRAWARRAYSPROC)                                          \
    X(glEnable, PFNGLENABLEPROC)                                                  \
    X(glEnableVertexAttribArray, PFNGLENABLEVERTEXATTRIBARRAYPROC)                \
    X(glFinish, PFNGLFINISHPROC)                                                  \
    X(glFramebufferRenderbuffer, PFNGLFRAMEBUFFERRENDERBUFFERPROC)                \
    X(glFramebufferTexture2D, PFNGLFRAMEBUFFERTEXTURE2DPROC)                      \
    X(glGenBuffers, PFNGLGENBUFFERSPROC)                                          \
    X(glGenFramebuffers, PFNGLGENFRAMEBUFFERSPROC)                                \
    X(glGenerateMipmap, PFNGLGENERATEMIPMAPPROC)                                  \
    X(glGenRenderbuffers, PFNGLGENRENDERBUFFERSPROC)                              \
    X(glGenTextures, PFNGLGENTEXTURESPROC)                                        \
    X(glGenVertexArrays, PFNGLGENVERTEXARRAYSPROC)                                \
    X(glGetError, PFNGLGETERRORPROC)                                              \
    X(glGetIntegerv, PFNGLGETINTEGERVPROC)                                        \
    X(glGetProgramInfoLog, PFNGLGETPROGRAMINFOLOGPROC)                            \
    X(glGetProgramiv, PFNGLGETPROGRAMIVPROC)                                      \
    X(glGetShaderInfoLog, PFNGLGETSHADERINFOLOGPROC)                              \
    X(glGetShaderiv, PFNGLGETSHADERIVPROC)                                        \
    X(glGetString, PFNGLGETSTRINGPROC)                                            \
    X(glGetUniformLocation, PFNGLGETUNIFORMLOCATIONPROC)                          \
    X(glLinkProgram, PFNGLLINKPROGRAMPROC)                                        \
    X(glPixelStorei, PFNGLPIXELSTOREIPROC)                                        \
    X(glReadBuffer, PFNGLREADBUFFERPROC)                                          \
    X(glReadPixels, PFNGLREADPIXELSPROC)                                          \
    X(glRenderbufferStorageMultisample, PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC)  \
    X(glScissor, PFNGLSCISSORPROC)                                                \
    X(glShaderSource, PFNGLSHADERSOURCEPROC)                                      \
    X(glTexImage2D, PFNGLTEXIMAGE2DPROC)                                          \
    X(glTexParameteri, PFNGLTEXPARAMETERIPROC)                                    \
    X(glTexSubImage2D, PFNGLTEXSUBIMAGE2DPROC)                                    \
    X(glUniform1f, PFNGLUNIFORM1FPROC)                                            \
    X(glUniform1i, PFNGLUNIFORM1IPROC)                                            \
    X(glUniform2f, PFNGLUNIFORM2FPROC)                                            \
    X(glUniform3f, PFNGLUNIFORM3FPROC)                                            \
    X(glUniform4f, PFNGLUNIFORM4FPROC)                                            \
    X(glUseProgram, PFNGLUSEPROGRAMPROC)                                          \
    X(glVertexAttribPointer, PFNGLVERTEXATTRIBPOINTERPROC)                        \
    X(glViewport, PFNGLVIEWPORTPROC)

#define PK_GL_DECLARE(name, type) extern type name;
PK_GL_FUNCTIONS(PK_GL_DECLARE)
#undef PK_GL_DECLARE

namespace pk {

// Fills every pointer above from the current context. Returns the name of the first one missing,
// or nullptr when all are there.
const char* load_gl();

// True when the context is desktop OpenGL (3.3 core) rather than OpenGL ES: shaders then start
// with "#version 330 core" instead of "#version 300 es". Set by App when it makes the context.
extern bool gl_desktop;

// "#version 300 es\nprecision mediump float;\n" or the desktop equivalent, for the start of a shader.
const char* glsl_header();

}  // namespace pk
