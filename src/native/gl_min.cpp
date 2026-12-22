// OpenGL function table for the in-module renderer (see gl_min.h).
#include "gl_min.h"

namespace nat {
namespace gl {

PFN_glActiveTexture ActiveTexture = nullptr;
PFN_glAttachShader AttachShader = nullptr;
PFN_glBindAttribLocation BindAttribLocation = nullptr;
PFN_glBindBuffer BindBuffer = nullptr;
PFN_glBindFramebuffer BindFramebuffer = nullptr;
PFN_glBindTexture BindTexture = nullptr;
PFN_glBufferData BufferData = nullptr;
PFN_glClear Clear = nullptr;
PFN_glClearColor ClearColor = nullptr;
PFN_glCompileShader CompileShader = nullptr;
PFN_glCreateProgram CreateProgram = nullptr;
PFN_glCreateShader CreateShader = nullptr;
PFN_glDeleteBuffers DeleteBuffers = nullptr;
PFN_glDeleteFramebuffers DeleteFramebuffers = nullptr;
PFN_glDeleteProgram DeleteProgram = nullptr;
PFN_glDeleteShader DeleteShader = nullptr;
PFN_glDeleteTextures DeleteTextures = nullptr;
PFN_glDisable Disable = nullptr;
PFN_glDisableVertexAttribArray DisableVertexAttribArray = nullptr;
PFN_glDrawArrays DrawArrays = nullptr;
PFN_glEnable Enable = nullptr;
PFN_glEnableVertexAttribArray EnableVertexAttribArray = nullptr;
PFN_glFramebufferTexture2D FramebufferTexture2D = nullptr;
PFN_glGenBuffers GenBuffers = nullptr;
PFN_glGenFramebuffers GenFramebuffers = nullptr;
PFN_glGenTextures GenTextures = nullptr;
PFN_glGetIntegerv GetIntegerv = nullptr;
PFN_glGetProgramInfoLog GetProgramInfoLog = nullptr;
PFN_glGetProgramiv GetProgramiv = nullptr;
PFN_glGetShaderInfoLog GetShaderInfoLog = nullptr;
PFN_glGetShaderiv GetShaderiv = nullptr;
PFN_glGetUniformLocation GetUniformLocation = nullptr;
PFN_glGetVertexAttribiv GetVertexAttribiv = nullptr;
PFN_glIsEnabled IsEnabled = nullptr;
PFN_glLinkProgram LinkProgram = nullptr;
PFN_glPixelStorei PixelStorei = nullptr;
PFN_glReadPixels ReadPixels = nullptr;
PFN_glShaderSource ShaderSource = nullptr;
PFN_glTexImage2D TexImage2D = nullptr;
PFN_glTexParameteri TexParameteri = nullptr;
PFN_glUniform1f Uniform1f = nullptr;
PFN_glUniform1i Uniform1i = nullptr;
PFN_glUniform2f Uniform2f = nullptr;
PFN_glUniform3f Uniform3f = nullptr;
PFN_glUniform4f Uniform4f = nullptr;
PFN_glUseProgram UseProgram = nullptr;
PFN_glVertexAttribPointer VertexAttribPointer = nullptr;
PFN_glViewport Viewport = nullptr;

bool load(const std::function<void*(const char*)>& getProc) {
	if (!getProc)
		return false;
	bool ok = true;
	ActiveTexture = (PFN_glActiveTexture) getProc("glActiveTexture");
	ok = ok && ActiveTexture;
	AttachShader = (PFN_glAttachShader) getProc("glAttachShader");
	ok = ok && AttachShader;
	BindAttribLocation = (PFN_glBindAttribLocation) getProc("glBindAttribLocation");
	ok = ok && BindAttribLocation;
	BindBuffer = (PFN_glBindBuffer) getProc("glBindBuffer");
	ok = ok && BindBuffer;
	BindFramebuffer = (PFN_glBindFramebuffer) getProc("glBindFramebuffer");
	if (!BindFramebuffer)
		BindFramebuffer = (PFN_glBindFramebuffer) getProc("glBindFramebufferEXT");
	ok = ok && BindFramebuffer;
	BindTexture = (PFN_glBindTexture) getProc("glBindTexture");
	ok = ok && BindTexture;
	BufferData = (PFN_glBufferData) getProc("glBufferData");
	ok = ok && BufferData;
	Clear = (PFN_glClear) getProc("glClear");
	ok = ok && Clear;
	ClearColor = (PFN_glClearColor) getProc("glClearColor");
	ok = ok && ClearColor;
	CompileShader = (PFN_glCompileShader) getProc("glCompileShader");
	ok = ok && CompileShader;
	CreateProgram = (PFN_glCreateProgram) getProc("glCreateProgram");
	ok = ok && CreateProgram;
	CreateShader = (PFN_glCreateShader) getProc("glCreateShader");
	ok = ok && CreateShader;
	DeleteBuffers = (PFN_glDeleteBuffers) getProc("glDeleteBuffers");
	ok = ok && DeleteBuffers;
	DeleteFramebuffers = (PFN_glDeleteFramebuffers) getProc("glDeleteFramebuffers");
	if (!DeleteFramebuffers)
		DeleteFramebuffers = (PFN_glDeleteFramebuffers) getProc("glDeleteFramebuffersEXT");
	ok = ok && DeleteFramebuffers;
	DeleteProgram = (PFN_glDeleteProgram) getProc("glDeleteProgram");
	ok = ok && DeleteProgram;
	DeleteShader = (PFN_glDeleteShader) getProc("glDeleteShader");
	ok = ok && DeleteShader;
	DeleteTextures = (PFN_glDeleteTextures) getProc("glDeleteTextures");
	ok = ok && DeleteTextures;
	Disable = (PFN_glDisable) getProc("glDisable");
	ok = ok && Disable;
	DisableVertexAttribArray = (PFN_glDisableVertexAttribArray) getProc("glDisableVertexAttribArray");
	ok = ok && DisableVertexAttribArray;
	DrawArrays = (PFN_glDrawArrays) getProc("glDrawArrays");
	ok = ok && DrawArrays;
	Enable = (PFN_glEnable) getProc("glEnable");
	ok = ok && Enable;
	EnableVertexAttribArray = (PFN_glEnableVertexAttribArray) getProc("glEnableVertexAttribArray");
	ok = ok && EnableVertexAttribArray;
	FramebufferTexture2D = (PFN_glFramebufferTexture2D) getProc("glFramebufferTexture2D");
	if (!FramebufferTexture2D)
		FramebufferTexture2D = (PFN_glFramebufferTexture2D) getProc("glFramebufferTexture2DEXT");
	ok = ok && FramebufferTexture2D;
	GenBuffers = (PFN_glGenBuffers) getProc("glGenBuffers");
	ok = ok && GenBuffers;
	GenFramebuffers = (PFN_glGenFramebuffers) getProc("glGenFramebuffers");
	if (!GenFramebuffers)
		GenFramebuffers = (PFN_glGenFramebuffers) getProc("glGenFramebuffersEXT");
	ok = ok && GenFramebuffers;
	GenTextures = (PFN_glGenTextures) getProc("glGenTextures");
	ok = ok && GenTextures;
	GetIntegerv = (PFN_glGetIntegerv) getProc("glGetIntegerv");
	ok = ok && GetIntegerv;
	GetProgramInfoLog = (PFN_glGetProgramInfoLog) getProc("glGetProgramInfoLog");
	ok = ok && GetProgramInfoLog;
	GetProgramiv = (PFN_glGetProgramiv) getProc("glGetProgramiv");
	ok = ok && GetProgramiv;
	GetShaderInfoLog = (PFN_glGetShaderInfoLog) getProc("glGetShaderInfoLog");
	ok = ok && GetShaderInfoLog;
	GetShaderiv = (PFN_glGetShaderiv) getProc("glGetShaderiv");
	ok = ok && GetShaderiv;
	GetUniformLocation = (PFN_glGetUniformLocation) getProc("glGetUniformLocation");
	ok = ok && GetUniformLocation;
	GetVertexAttribiv = (PFN_glGetVertexAttribiv) getProc("glGetVertexAttribiv");
	ok = ok && GetVertexAttribiv;
	IsEnabled = (PFN_glIsEnabled) getProc("glIsEnabled");
	ok = ok && IsEnabled;
	LinkProgram = (PFN_glLinkProgram) getProc("glLinkProgram");
	ok = ok && LinkProgram;
	PixelStorei = (PFN_glPixelStorei) getProc("glPixelStorei");
	ok = ok && PixelStorei;
	ReadPixels = (PFN_glReadPixels) getProc("glReadPixels");
	ok = ok && ReadPixels;
	ShaderSource = (PFN_glShaderSource) getProc("glShaderSource");
	ok = ok && ShaderSource;
	TexImage2D = (PFN_glTexImage2D) getProc("glTexImage2D");
	ok = ok && TexImage2D;
	TexParameteri = (PFN_glTexParameteri) getProc("glTexParameteri");
	ok = ok && TexParameteri;
	Uniform1f = (PFN_glUniform1f) getProc("glUniform1f");
	ok = ok && Uniform1f;
	Uniform1i = (PFN_glUniform1i) getProc("glUniform1i");
	ok = ok && Uniform1i;
	Uniform2f = (PFN_glUniform2f) getProc("glUniform2f");
	ok = ok && Uniform2f;
	Uniform3f = (PFN_glUniform3f) getProc("glUniform3f");
	ok = ok && Uniform3f;
	Uniform4f = (PFN_glUniform4f) getProc("glUniform4f");
	ok = ok && Uniform4f;
	UseProgram = (PFN_glUseProgram) getProc("glUseProgram");
	ok = ok && UseProgram;
	VertexAttribPointer = (PFN_glVertexAttribPointer) getProc("glVertexAttribPointer");
	ok = ok && VertexAttribPointer;
	Viewport = (PFN_glViewport) getProc("glViewport");
	ok = ok && Viewport;
	return ok;
}

} // namespace gl
} // namespace nat
