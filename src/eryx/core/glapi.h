/*
 * The GL entry points the core uses, the same names on both hosts.
 * The browser has them from <GLES3/gl3.h>. On Windows opengl32.dll
 * exports only GL 1.1, so everything newer is a function pointer of
 * the GL name, filled by GlApi_Load once a 3.3 core context is
 * current. Constants GL 1.1's header lacks are defined here.
 */
#ifndef ERYX_GLAPI_H
#define ERYX_GLAPI_H

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>

typedef double GLdouble;

#define GL_MULTISAMPLE 0x809d

inline void glClearDepth(double depth)
{
	glClearDepthf((GLfloat)depth);
}
#else
#include <windows.h>
#include <GL/gl.h>
#include <stddef.h>

typedef char      GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

#define GL_MULTISAMPLE          0x809d
#define GL_ARRAY_BUFFER         0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW          0x88e4
#define GL_DYNAMIC_DRAW         0x88e8
#define GL_STREAM_DRAW          0x88e0
#define GL_FRAGMENT_SHADER      0x8b30
#define GL_VERTEX_SHADER        0x8b31
#define GL_COMPILE_STATUS       0x8b81
#define GL_LINK_STATUS          0x8b82
#define GL_INFO_LOG_LENGTH      0x8b84
#define GL_TEXTURE0             0x84c0
#define GL_CLAMP_TO_EDGE        0x812f

#define GLAPI_FUNCS(X) \
    X(void,   glGenBuffers, (GLsizei n, GLuint *buffers)) \
    X(void,   glDeleteBuffers, (GLsizei n, const GLuint *buffers)) \
    X(void,   glBindBuffer, (GLenum target, GLuint buffer)) \
    X(void,   glBufferData, (GLenum target, GLsizeiptr size, const void *data, GLenum usage)) \
    X(void,   glBufferSubData, (GLenum target, GLintptr offset, GLsizeiptr size, \
                                 const void *data)) \
    X(void,   glGenVertexArrays, (GLsizei n, GLuint *arrays)) \
    X(void,   glBindVertexArray, (GLuint array)) \
    X(void,   glVertexAttribPointer, (GLuint index, GLint size, GLenum type, GLboolean normalized, \
                                      GLsizei stride, const void *pointer)) \
    X(void,   glEnableVertexAttribArray, (GLuint index)) \
    X(void,   glVertexAttribDivisor, (GLuint index, GLuint divisor)) \
    X(void,   glDrawArraysInstanced, (GLenum mode, GLint first, GLsizei count, \
                                      GLsizei instancecount)) \
    X(void,   glDisableVertexAttribArray, (GLuint index)) \
    X(GLuint, glCreateShader, (GLenum type)) \
    X(void,   glDeleteShader, (GLuint shader)) \
    X(void,   glShaderSource, (GLuint shader, GLsizei count, const GLchar *const *string, \
                               const GLint *length)) \
    X(void,   glCompileShader, (GLuint shader)) \
    X(void,   glGetShaderiv, (GLuint shader, GLenum pname, GLint *params)) \
    X(void,   glGetShaderInfoLog, (GLuint shader, GLsizei size, GLsizei *length, GLchar *log)) \
    X(GLuint, glCreateProgram, (void)) \
    X(void,   glAttachShader, (GLuint program, GLuint shader)) \
    X(void,   glBindAttribLocation, (GLuint program, GLuint index, const GLchar *name)) \
    X(void,   glLinkProgram, (GLuint program)) \
    X(void,   glGetProgramiv, (GLuint program, GLenum pname, GLint *params)) \
    X(void,   glGetProgramInfoLog, (GLuint program, GLsizei size, GLsizei *length, GLchar *log)) \
    X(void,   glUseProgram, (GLuint program)) \
    X(GLint,  glGetUniformLocation, (GLuint program, const GLchar *name)) \
    X(void,   glUniform1i, (GLint location, GLint v0)) \
    X(void,   glUniform1f, (GLint location, GLfloat v0)) \
    X(void,   glUniform4f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3)) \
    X(void,   glUniform4fv, (GLint location, GLsizei count, const GLfloat *value)) \
    X(void,   glUniformMatrix3fv, (GLint location, GLsizei count, GLboolean transpose, \
                                   const GLfloat *value)) \
    X(void,   glUniformMatrix4fv, (GLint location, GLsizei count, GLboolean transpose, \
                                   const GLfloat *value)) \
    X(void,   glActiveTexture, (GLenum texture))

#define GLAPI_DECLARE(ret, name, params) \
    typedef ret (APIENTRY *PFN_##name) params; \
    extern PFN_##name name;
GLAPI_FUNCS(GLAPI_DECLARE)
#undef GLAPI_DECLARE

#endif

/* Fills the pointers on Windows; true when every one was found. */
bool GlApi_Load(void);

#endif
