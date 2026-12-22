// The few OpenGL calls the in-module renderer makes, looked up at run time
// through the host (glfwGetProcAddress in Rack), so the plugin links to no
// OpenGL library or loader and uses the context Rack already has.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

#if defined(_WIN32)
#define NAT_GLAPI __stdcall
#else
#define NAT_GLAPI
#endif

namespace nat {

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef char GLchar;
typedef std::ptrdiff_t GLsizeiptr;

static const GLenum GL_ACTIVE_TEXTURE = 0x84E0;
static const GLenum GL_ARRAY_BUFFER = 0x8892;
static const GLenum GL_ARRAY_BUFFER_BINDING = 0x8894;
static const GLenum GL_BLEND = 0xBE2;
static const GLenum GL_CLAMP_TO_EDGE = 0x812F;
static const GLenum GL_COLOR_ATTACHMENT0 = 0x8CE0;
static const GLenum GL_COLOR_BUFFER_BIT = 0x4000;
static const GLenum GL_COMPILE_STATUS = 0x8B81;
static const GLenum GL_CULL_FACE = 0xB44;
static const GLenum GL_CURRENT_PROGRAM = 0x8B8D;
static const GLenum GL_DEPTH_TEST = 0xB71;
static const GLenum GL_FALSE = 0x0;
static const GLenum GL_FLOAT = 0x1406;
static const GLenum GL_FRAGMENT_SHADER = 0x8B30;
static const GLenum GL_FRAMEBUFFER = 0x8D40;
static const GLenum GL_FRAMEBUFFER_BINDING = 0x8CA6;
static const GLenum GL_INFO_LOG_LENGTH = 0x8B84;
static const GLenum GL_LINEAR = 0x2601;
static const GLenum GL_LINK_STATUS = 0x8B82;
static const GLenum GL_NEAREST = 0x2600;
static const GLenum GL_PACK_ALIGNMENT = 0xD05;
static const GLenum GL_RGBA = 0x1908;
static const GLenum GL_SCISSOR_TEST = 0xC11;
static const GLenum GL_STATIC_DRAW = 0x88E4;
static const GLenum GL_STENCIL_TEST = 0xB90;
static const GLenum GL_TEXTURE0 = 0x84C0;
static const GLenum GL_TEXTURE_2D = 0xDE1;
static const GLenum GL_TEXTURE_BINDING_2D = 0x8069;
static const GLenum GL_TEXTURE_MAG_FILTER = 0x2800;
static const GLenum GL_TEXTURE_MIN_FILTER = 0x2801;
static const GLenum GL_TEXTURE_WRAP_S = 0x2802;
static const GLenum GL_TEXTURE_WRAP_T = 0x2803;
static const GLenum GL_TRIANGLES = 0x4;
static const GLenum GL_UNPACK_ALIGNMENT = 0xCF5;
static const GLenum GL_UNSIGNED_BYTE = 0x1401;
static const GLenum GL_VERTEX_ATTRIB_ARRAY_ENABLED = 0x8622;
static const GLenum GL_VERTEX_SHADER = 0x8B31;
static const GLenum GL_VIEWPORT = 0xBA2;

typedef void (NAT_GLAPI* PFN_glActiveTexture)(GLenum texture);
typedef void (NAT_GLAPI* PFN_glAttachShader)(GLuint program, GLuint shader);
typedef void (NAT_GLAPI* PFN_glBindAttribLocation)(GLuint program, GLuint index, const GLchar* name);
typedef void (NAT_GLAPI* PFN_glBindBuffer)(GLenum target, GLuint buffer);
typedef void (NAT_GLAPI* PFN_glBindFramebuffer)(GLenum target, GLuint framebuffer);
typedef void (NAT_GLAPI* PFN_glBindTexture)(GLenum target, GLuint texture);
typedef void (NAT_GLAPI* PFN_glBufferData)(GLenum target, GLsizeiptr size, const void* data, GLenum usage);
typedef void (NAT_GLAPI* PFN_glClear)(GLbitfield mask);
typedef void (NAT_GLAPI* PFN_glClearColor)(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
typedef void (NAT_GLAPI* PFN_glCompileShader)(GLuint shader);
typedef GLuint (NAT_GLAPI* PFN_glCreateProgram)(void);
typedef GLuint (NAT_GLAPI* PFN_glCreateShader)(GLenum type);
typedef void (NAT_GLAPI* PFN_glDeleteBuffers)(GLsizei n, const GLuint* buffers);
typedef void (NAT_GLAPI* PFN_glDeleteFramebuffers)(GLsizei n, const GLuint* framebuffers);
typedef void (NAT_GLAPI* PFN_glDeleteProgram)(GLuint program);
typedef void (NAT_GLAPI* PFN_glDeleteShader)(GLuint shader);
typedef void (NAT_GLAPI* PFN_glDeleteTextures)(GLsizei n, const GLuint* textures);
typedef void (NAT_GLAPI* PFN_glDisable)(GLenum cap);
typedef void (NAT_GLAPI* PFN_glDisableVertexAttribArray)(GLuint index);
typedef void (NAT_GLAPI* PFN_glDrawArrays)(GLenum mode, GLint first, GLsizei count);
typedef void (NAT_GLAPI* PFN_glEnable)(GLenum cap);
typedef void (NAT_GLAPI* PFN_glEnableVertexAttribArray)(GLuint index);
typedef void (NAT_GLAPI* PFN_glFramebufferTexture2D)(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level);
typedef void (NAT_GLAPI* PFN_glGenBuffers)(GLsizei n, GLuint* buffers);
typedef void (NAT_GLAPI* PFN_glGenFramebuffers)(GLsizei n, GLuint* framebuffers);
typedef void (NAT_GLAPI* PFN_glGenTextures)(GLsizei n, GLuint* textures);
typedef void (NAT_GLAPI* PFN_glGetIntegerv)(GLenum pname, GLint* data);
typedef void (NAT_GLAPI* PFN_glGetProgramInfoLog)(GLuint program, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef void (NAT_GLAPI* PFN_glGetProgramiv)(GLuint program, GLenum pname, GLint* params);
typedef void (NAT_GLAPI* PFN_glGetShaderInfoLog)(GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef void (NAT_GLAPI* PFN_glGetShaderiv)(GLuint shader, GLenum pname, GLint* params);
typedef GLint (NAT_GLAPI* PFN_glGetUniformLocation)(GLuint program, const GLchar* name);
typedef void (NAT_GLAPI* PFN_glGetVertexAttribiv)(GLuint index, GLenum pname, GLint* params);
typedef GLboolean (NAT_GLAPI* PFN_glIsEnabled)(GLenum cap);
typedef void (NAT_GLAPI* PFN_glLinkProgram)(GLuint program);
typedef void (NAT_GLAPI* PFN_glPixelStorei)(GLenum pname, GLint param);
typedef void (NAT_GLAPI* PFN_glReadPixels)(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void* pixels);
typedef void (NAT_GLAPI* PFN_glShaderSource)(GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length);
typedef void (NAT_GLAPI* PFN_glTexImage2D)(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels);
typedef void (NAT_GLAPI* PFN_glTexParameteri)(GLenum target, GLenum pname, GLint param);
typedef void (NAT_GLAPI* PFN_glUniform1f)(GLint location, GLfloat v0);
typedef void (NAT_GLAPI* PFN_glUniform1i)(GLint location, GLint v0);
typedef void (NAT_GLAPI* PFN_glUniform2f)(GLint location, GLfloat v0, GLfloat v1);
typedef void (NAT_GLAPI* PFN_glUniform3f)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2);
typedef void (NAT_GLAPI* PFN_glUniform4f)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3);
typedef void (NAT_GLAPI* PFN_glUseProgram)(GLuint program);
typedef void (NAT_GLAPI* PFN_glVertexAttribPointer)(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer);
typedef void (NAT_GLAPI* PFN_glViewport)(GLint x, GLint y, GLsizei width, GLsizei height);

namespace gl {
extern PFN_glActiveTexture ActiveTexture;
extern PFN_glAttachShader AttachShader;
extern PFN_glBindAttribLocation BindAttribLocation;
extern PFN_glBindBuffer BindBuffer;
extern PFN_glBindFramebuffer BindFramebuffer;
extern PFN_glBindTexture BindTexture;
extern PFN_glBufferData BufferData;
extern PFN_glClear Clear;
extern PFN_glClearColor ClearColor;
extern PFN_glCompileShader CompileShader;
extern PFN_glCreateProgram CreateProgram;
extern PFN_glCreateShader CreateShader;
extern PFN_glDeleteBuffers DeleteBuffers;
extern PFN_glDeleteFramebuffers DeleteFramebuffers;
extern PFN_glDeleteProgram DeleteProgram;
extern PFN_glDeleteShader DeleteShader;
extern PFN_glDeleteTextures DeleteTextures;
extern PFN_glDisable Disable;
extern PFN_glDisableVertexAttribArray DisableVertexAttribArray;
extern PFN_glDrawArrays DrawArrays;
extern PFN_glEnable Enable;
extern PFN_glEnableVertexAttribArray EnableVertexAttribArray;
extern PFN_glFramebufferTexture2D FramebufferTexture2D;
extern PFN_glGenBuffers GenBuffers;
extern PFN_glGenFramebuffers GenFramebuffers;
extern PFN_glGenTextures GenTextures;
extern PFN_glGetIntegerv GetIntegerv;
extern PFN_glGetProgramInfoLog GetProgramInfoLog;
extern PFN_glGetProgramiv GetProgramiv;
extern PFN_glGetShaderInfoLog GetShaderInfoLog;
extern PFN_glGetShaderiv GetShaderiv;
extern PFN_glGetUniformLocation GetUniformLocation;
extern PFN_glGetVertexAttribiv GetVertexAttribiv;
extern PFN_glIsEnabled IsEnabled;
extern PFN_glLinkProgram LinkProgram;
extern PFN_glPixelStorei PixelStorei;
extern PFN_glReadPixels ReadPixels;
extern PFN_glShaderSource ShaderSource;
extern PFN_glTexImage2D TexImage2D;
extern PFN_glTexParameteri TexParameteri;
extern PFN_glUniform1f Uniform1f;
extern PFN_glUniform1i Uniform1i;
extern PFN_glUniform2f Uniform2f;
extern PFN_glUniform3f Uniform3f;
extern PFN_glUniform4f Uniform4f;
extern PFN_glUseProgram UseProgram;
extern PFN_glVertexAttribPointer VertexAttribPointer;
extern PFN_glViewport Viewport;
/** Looks up every function; false if one is missing. */
bool load(const std::function<void*(const char*)>& getProc);
} // namespace gl

#define glActiveTexture ::nat::gl::ActiveTexture
#define glAttachShader ::nat::gl::AttachShader
#define glBindAttribLocation ::nat::gl::BindAttribLocation
#define glBindBuffer ::nat::gl::BindBuffer
#define glBindFramebuffer ::nat::gl::BindFramebuffer
#define glBindTexture ::nat::gl::BindTexture
#define glBufferData ::nat::gl::BufferData
#define glClear ::nat::gl::Clear
#define glClearColor ::nat::gl::ClearColor
#define glCompileShader ::nat::gl::CompileShader
#define glCreateProgram ::nat::gl::CreateProgram
#define glCreateShader ::nat::gl::CreateShader
#define glDeleteBuffers ::nat::gl::DeleteBuffers
#define glDeleteFramebuffers ::nat::gl::DeleteFramebuffers
#define glDeleteProgram ::nat::gl::DeleteProgram
#define glDeleteShader ::nat::gl::DeleteShader
#define glDeleteTextures ::nat::gl::DeleteTextures
#define glDisable ::nat::gl::Disable
#define glDisableVertexAttribArray ::nat::gl::DisableVertexAttribArray
#define glDrawArrays ::nat::gl::DrawArrays
#define glEnable ::nat::gl::Enable
#define glEnableVertexAttribArray ::nat::gl::EnableVertexAttribArray
#define glFramebufferTexture2D ::nat::gl::FramebufferTexture2D
#define glGenBuffers ::nat::gl::GenBuffers
#define glGenFramebuffers ::nat::gl::GenFramebuffers
#define glGenTextures ::nat::gl::GenTextures
#define glGetIntegerv ::nat::gl::GetIntegerv
#define glGetProgramInfoLog ::nat::gl::GetProgramInfoLog
#define glGetProgramiv ::nat::gl::GetProgramiv
#define glGetShaderInfoLog ::nat::gl::GetShaderInfoLog
#define glGetShaderiv ::nat::gl::GetShaderiv
#define glGetUniformLocation ::nat::gl::GetUniformLocation
#define glGetVertexAttribiv ::nat::gl::GetVertexAttribiv
#define glIsEnabled ::nat::gl::IsEnabled
#define glLinkProgram ::nat::gl::LinkProgram
#define glPixelStorei ::nat::gl::PixelStorei
#define glReadPixels ::nat::gl::ReadPixels
#define glShaderSource ::nat::gl::ShaderSource
#define glTexImage2D ::nat::gl::TexImage2D
#define glTexParameteri ::nat::gl::TexParameteri
#define glUniform1f ::nat::gl::Uniform1f
#define glUniform1i ::nat::gl::Uniform1i
#define glUniform2f ::nat::gl::Uniform2f
#define glUniform3f ::nat::gl::Uniform3f
#define glUniform4f ::nat::gl::Uniform4f
#define glUseProgram ::nat::gl::UseProgram
#define glVertexAttribPointer ::nat::gl::VertexAttribPointer
#define glViewport ::nat::gl::Viewport

} // namespace nat
