// Minimal OpenGL 3.3 core loader: the entry points this program uses.
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>

#include <cstddef>
#include <string>

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_RGBA8 0x8058
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_MAX_SAMPLES 0x8D57
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_STREAM_DRAW 0x88E0

#define GL_FUNCS(X)                                                                                          \
    X(void, glGenVertexArrays, (GLsizei n, GLuint * a))                                                      \
    X(void, glBindVertexArray, (GLuint a))                                                                   \
    X(GLuint, glCreateShader, (GLenum t))                                                                    \
    X(void, glShaderSource, (GLuint s, GLsizei c, const GLchar* const* str, const GLint* len))               \
    X(void, glCompileShader, (GLuint s))                                                                     \
    X(void, glGetShaderiv, (GLuint s, GLenum p, GLint * v))                                                  \
    X(void, glGetShaderInfoLog, (GLuint s, GLsizei m, GLsizei * l, GLchar * log))                            \
    X(GLuint, glCreateProgram, (void))                                                                       \
    X(void, glAttachShader, (GLuint p, GLuint s))                                                            \
    X(void, glLinkProgram, (GLuint p))                                                                       \
    X(void, glGetProgramiv, (GLuint p, GLenum e, GLint * v))                                                 \
    X(void, glGetProgramInfoLog, (GLuint p, GLsizei m, GLsizei * l, GLchar * log))                           \
    X(void, glDeleteShader, (GLuint s))                                                                      \
    X(void, glDeleteProgram, (GLuint p))                                                                     \
    X(void, glUseProgram, (GLuint p))                                                                        \
    X(GLint, glGetUniformLocation, (GLuint p, const GLchar* n))                                              \
    X(void, glUniform1i, (GLint l, GLint v))                                                                 \
    X(void, glUniform1f, (GLint l, GLfloat v))                                                               \
    X(void, glUniform2f, (GLint l, GLfloat a, GLfloat b))                                                    \
    X(void, glUniform3f, (GLint l, GLfloat a, GLfloat b, GLfloat c))                                         \
    X(void, glUniform4f, (GLint l, GLfloat a, GLfloat b, GLfloat c, GLfloat d))                              \
    X(void, glUniform3fv, (GLint l, GLsizei n, const GLfloat* v))                                            \
    X(void, glUniform4fv, (GLint l, GLsizei n, const GLfloat* v))                                            \
    X(void, glUniformMatrix4fv, (GLint l, GLsizei n, GLboolean t, const GLfloat* v))                         \
    X(void, glGenFramebuffers, (GLsizei n, GLuint * f))                                                      \
    X(void, glBindFramebuffer, (GLenum t, GLuint f))                                                         \
    X(GLenum, glCheckFramebufferStatus, (GLenum t))                                                          \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint* f))                                              \
    X(void, glGenRenderbuffers, (GLsizei n, GLuint * r))                                                     \
    X(void, glBindRenderbuffer, (GLenum t, GLuint r))                                                        \
    X(void, glRenderbufferStorageMultisample, (GLenum t, GLsizei s, GLenum f, GLsizei w, GLsizei h))         \
    X(void, glFramebufferRenderbuffer, (GLenum t, GLenum a, GLenum rt, GLuint r))                            \
    X(void, glDeleteRenderbuffers, (GLsizei n, const GLuint* r))                                             \
    X(void, glBlitFramebuffer, (GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum fl)) \
    X(void, glGenBuffers, (GLsizei n, GLuint * b))                                                           \
    X(void, glBindBuffer, (GLenum t, GLuint b))                                                              \
    X(void, glBufferData, (GLenum t, GLsizeiptr s, const void* d, GLenum u))                                 \
    X(void, glBufferSubData, (GLenum t, GLintptr o, GLsizeiptr s, const void* d))                            \
    X(void, glEnableVertexAttribArray, (GLuint i))                                                           \
    X(void, glVertexAttribPointer, (GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void* p))    \
    X(void, glVertexAttribDivisor, (GLuint i, GLuint d))                                                     \
    X(void, glDrawArraysInstanced, (GLenum m, GLint f, GLsizei c, GLsizei n))                                \
    X(void, glDrawElementsInstanced, (GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n))

#define X(ret, name, args)                   \
    typedef ret(APIENTRY* PFN_##name) args; \
    extern PFN_##name name;
GL_FUNCS(X)
#undef X

namespace gl {

// Resolves every function in GL_FUNCS; needs a current context. On failure
// 'missing' names the first function that could not be found.
bool LoadFunctions(std::string& missing);

// Draws one triangle covering the viewport (positions come from gl_VertexID).
void DrawFullscreenTriangle();

}  // namespace gl
