// Cymatix in-module renderer: QuickJS host and OpenGL renderer.
#include "NativeEngine.hpp"

#include "gl_min.h"

extern "C" {
#include "../quickjs/quickjs.h"
}

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace nat {

const char* DEFAULT_CODE = R"JS(// Cymatix in VCV Rack. Ctrl+Shift+Enter in the Editor runs it and saves it in the patch.
// CV 1 (0-10 V) sets the stripes, CV 2 (+/-5 V) scrolls them,
// CV 3 turns the picture, CV 4 sets the mirror count,
// knobs K1 and K2 set the noise warp.
osc(uni(1, 4, 60), bi(2, -0.2, 0.2), 1.2)
  .rotate(bi(3, -3.14, 3.14))
  .kaleid(() => Math.round(uni(4, 2, 8)()))
  .modulate(noise(knob(1, 0.5, 6)), knob(2, 0, 0.4))
  .out()

// Back to Rack: centre brightness on OUT 1 (0-10 V),
// a sine following the patch's time on OUT 2 (+/-5 V).
outUni(1, () => pixel(0.5, 0.5))
outBi(2, () => Math.sin(time * 2))
)JS";

static double nowMs() {
	using namespace std::chrono;
	return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

static bool readFile(const std::string& path, std::string& out) {
	std::ifstream f(path, std::ios::binary);
	if (!f)
		return false;
	std::stringstream ss;
	ss << f.rdbuf();
	out = ss.str();
	return true;
}

// ---------------------------------------------------------------- OpenGL
static const char* VERT_SRC =
	"attribute vec2 position;\n"
	"varying vec2 uv;\n"
	"void main () {\n"
	"  uv = position;\n"
	"  gl_Position = vec4(2.0 * position - 1.0, 0.0, 1.0);\n"
	"}\n";

// Display: one output, or all four in quadrants like Hydra's render().
// Hydra shows its textures upside down on the canvas (st.y = 0 at the top),
// so the display flips them once, and the result is an ordinary texture.
static const char* BLIT_FRAG =
	"varying vec2 uv;\n"
	"uniform sampler2D tex0;\n"
	"uniform sampler2D tex1;\n"
	"uniform sampler2D tex2;\n"
	"uniform sampler2D tex3;\n"
	"uniform float quad;\n"
	"uniform float flip;\n"
	"void main () {\n"
	"  vec2 p = flip > 0.5 ? vec2(uv.x, 1.0 - uv.y) : uv;\n"
	"  if (quad < 0.5) { gl_FragColor = texture2D(tex0, p); return; }\n"
	"  vec2 st = p * 2.0;\n"
	"  vec2 q = floor(st);\n"
	"  st = fract(st);\n"
	"  if (q.y < 0.5) { if (q.x < 0.5) gl_FragColor = texture2D(tex0, st); else gl_FragColor = texture2D(tex2, st); }\n"
	"  else { if (q.x < 0.5) gl_FragColor = texture2D(tex1, st); else gl_FragColor = texture2D(tex3, st); }\n"
	"}\n";

struct Target {
	GLuint tex[2] = {0, 0};
	GLuint fbo[2] = {0, 0};
	int cur = 0;
	bool drawn = false;     // holds a picture
	GLuint prog = 0;
	int version = -1;
	bool active = false;    // has a pass
	GLint locTime = -1, locRes = -1, locPrev = -1;
	std::map<std::string, GLint> locs;
};

struct Uniform {
	std::string name;
	char kind = 'f';   // f float, v vector, t texture
	float v[4] = {};
	int n = 1;
	int tex = 0;       // >= 0 output id, < 0 source (black)
};

struct Pass {
	int out = 0;
	int version = 0;
	std::vector<Uniform> uniforms;
};

struct GlState {
	GLint fbo = 0, viewport[4] = {}, program = 0, activeTex = 0, tex0 = 0, arrayBuf = 0;
	GLint packAlign = 4, unpackAlign = 4;
	GLboolean blend = 0, scissor = 0, depth = 0, cull = 0, stencil = 0;
	GLint attrib0 = 0;

	void save() {
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
		glGetIntegerv(GL_VIEWPORT, viewport);
		glGetIntegerv(GL_CURRENT_PROGRAM, &program);
		glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTex);
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuf);
		glGetIntegerv(GL_PACK_ALIGNMENT, &packAlign);
		glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpackAlign);
		glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &attrib0);
		blend = glIsEnabled(GL_BLEND);
		scissor = glIsEnabled(GL_SCISSOR_TEST);
		depth = glIsEnabled(GL_DEPTH_TEST);
		cull = glIsEnabled(GL_CULL_FACE);
		stencil = glIsEnabled(GL_STENCIL_TEST);
	}
	static void set(GLenum cap, GLboolean on) {
		if (on)
			glEnable(cap);
		else
			glDisable(cap);
	}
	void restore() {
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
		glUseProgram(program);
		for (int i = 7; i >= 1; i--) {
			glActiveTexture(GL_TEXTURE0 + i);
			glBindTexture(GL_TEXTURE_2D, 0);
		}
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, tex0);
		glActiveTexture(activeTex);
		glBindBuffer(GL_ARRAY_BUFFER, arrayBuf);
		if (!attrib0)
			glDisableVertexAttribArray(0);
		glPixelStorei(GL_PACK_ALIGNMENT, packAlign);
		glPixelStorei(GL_UNPACK_ALIGNMENT, unpackAlign);
		set(GL_BLEND, blend);
		set(GL_SCISSOR_TEST, scissor);
		set(GL_DEPTH_TEST, depth);
		set(GL_CULL_FACE, cull);
		set(GL_STENCIL_TEST, stencil);
	}
};

struct Engine::Impl {
	Host host;
	JSRuntime* rt = nullptr;
	JSContext* ctx = nullptr;
	JSValue native = JS_UNDEFINED;
	JSValue frameFn = JS_UNDEFINED;
	JSValue runFn = JS_UNDEFINED;
	JSValue setPixelsFn = JS_UNDEFINED;
	JSValue shaderErrorFn = JS_UNDEFINED;
	JSValue recoverFn = JS_UNDEFINED;
	int failedFrames = 0;
	double deadline = 0.0;
	bool ok = false;

	// GL
	bool glReady = false;
	bool glLoaded = false;
	bool glFailed = false;
	int glslVersion = 120;
	int w = 0, h = 0;
	Target targets[NUM_TARGETS];
	GLuint vbo = 0;
	GLuint black = 0;
	GLuint blitProg = 0;
	GLint blitTex[4] = {-1, -1, -1, -1};
	GLint blitQuad = -1;
	GLint blitFlip = -1;
	GLuint dispTex = 0, dispFbo = 0;
	GLuint grabTex = 0, grabFbo = 0;
	int grabW = 0, grabH = 0;
	std::vector<uint8_t> grabBuf, grabFlip;

	// frame bookkeeping
	std::vector<double> frameTimes;
	float fps = 0.f;
	std::vector<Pass> passes;

	// ------------------------------------------------------------ QuickJS
	static int interrupt(JSRuntime* rt, void* opaque) {
		Impl* self = (Impl*) opaque;
		return self->deadline > 0.0 && nowMs() > self->deadline;
	}

	void arm(double ms) {
		deadline = nowMs() + ms;
	}
	void disarm() {
		deadline = 0.0;
	}

	std::string exceptionText() {
		JSValue exc = JS_GetException(ctx);
		std::string s;
		const char* c = JS_ToCString(ctx, exc);
		if (c) {
			s = c;
			JS_FreeCString(ctx, c);
		}
		JSValue stack = JS_GetPropertyStr(ctx, exc, "stack");
		if (!JS_IsUndefined(stack) && !JS_IsNull(stack)) {
			const char* st = JS_ToCString(ctx, stack);
			if (st && *st) {
				// first line of the stack is enough for the panel
				std::string line(st);
				size_t nl = line.find('\n');
				(void) nl;
			}
			if (st)
				JS_FreeCString(ctx, st);
		}
		JS_FreeValue(ctx, stack);
		JS_FreeValue(ctx, exc);
		return s;
	}

	void log(const std::string& msg, bool err) {
		if (host.log)
			host.log(msg, err);
	}

	void runJobs() {
		arm(200.0);
		JSContext* c;
		for (int i = 0; i < 1000; i++) {
			int r = JS_ExecutePendingJob(rt, &c);
			if (r <= 0) {
				if (r < 0)
					log(exceptionText(), true);
				break;
			}
		}
		disarm();
	}

	static Impl* self(JSContext* ctx) {
		return (Impl*) JS_GetContextOpaque(ctx);
	}

	static std::string str(JSContext* ctx, JSValueConst v) {
		std::string s;
		size_t len = 0;
		const char* c = JS_ToCStringLen(ctx, &len, v);
		if (c) {
			s.assign(c, len);
			JS_FreeCString(ctx, c);
		}
		return s;
	}

	static JSValue jsLog(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv) {
		std::string msg = argc > 0 ? str(ctx, argv[0]) : "";
		bool err = argc > 1 && JS_ToBool(ctx, argv[1]) > 0;
		self(ctx)->log(msg, err);
		return JS_UNDEFINED;
	}
	static JSValue jsNow(JSContext* ctx, JSValueConst, int, JSValueConst*) {
		return JS_NewFloat64(ctx, nowMs());
	}
	static JSValue jsReadWeb(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv) {
		std::string name = argc > 0 ? str(ctx, argv[0]) : "";
		// a bare file name inside the web folder only
		if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos || name.find("..") != std::string::npos)
			return JS_NULL;
		std::string text;
		if (!readFile(self(ctx)->host.webRoot + "/" + name, text))
			return JS_NULL;
		return JS_NewStringLen(ctx, text.data(), text.size());
	}
	static JSValue jsFetchStart(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv) {
		Impl* s = self(ctx);
		std::string url = argc > 0 ? str(ctx, argv[0]) : "";
		int id = s->host.fetchStart ? s->host.fetchStart(url) : 0;
		return JS_NewInt32(ctx, id);
	}
	static JSValue jsFetchPoll(JSContext* ctx, JSValueConst, int argc, JSValueConst* argv) {
		Impl* s = self(ctx);
		int32_t id = 0;
		if (argc > 0)
			JS_ToInt32(ctx, &id, argv[0]);
		std::string text = "the module can't fetch from the web here";
		int r = s->host.fetchPoll ? s->host.fetchPoll(id, text) : -1;
		if (r == 0)
			return JS_NULL;
		JSValue arr = JS_NewArray(ctx);
		JS_SetPropertyUint32(ctx, arr, 0, JS_NewBool(ctx, r > 0));
		JS_SetPropertyUint32(ctx, arr, 1, JS_NewStringLen(ctx, text.data(), text.size()));
		return arr;
	}

	static char* normalize(JSContext* ctx, const char* base, const char* name, void*) {
		// resolve "./x" and "../x" against the importing module's folder
		std::string b(base ? base : "");
		std::string n(name);
		std::string dir = b.find('/') == std::string::npos ? "" : b.substr(0, b.rfind('/') + 1);
		std::string path = (n.rfind("./", 0) == 0 || n.rfind("../", 0) == 0) ? dir + n : n;
		std::vector<std::string> parts;
		std::stringstream ss(path);
		std::string part;
		while (std::getline(ss, part, '/')) {
			if (part.empty() || part == ".")
				continue;
			if (part == "..") {
				if (!parts.empty())
					parts.pop_back();
				continue;
			}
			parts.push_back(part);
		}
		std::string out;
		for (size_t i = 0; i < parts.size(); i++)
			out += (i ? "/" : "") + parts[i];
		char* r = (char*) js_malloc(ctx, out.size() + 1);
		memcpy(r, out.c_str(), out.size() + 1);
		return r;
	}

	static JSModuleDef* loadModule(JSContext* ctx, const char* name, void*) {
		Impl* s = self(ctx);
		std::string text;
		if (!readFile(s->host.nativeRoot + "/" + name, text)) {
			JS_ThrowReferenceError(ctx, "could not load module %s", name);
			return nullptr;
		}
		JSValue fn = JS_Eval(ctx, text.data(), text.size(), name, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY);
		if (JS_IsException(fn))
			return nullptr;
		JSModuleDef* m = (JSModuleDef*) JS_VALUE_GET_PTR(fn);
		JS_FreeValue(ctx, fn);
		return m;
	}

	void setFn(JSValue obj, const char* name, JSCFunction* fn, int argc) {
		JS_SetPropertyStr(ctx, obj, name, JS_NewCFunction(ctx, fn, name, argc));
	}

	bool init(const Host& h, std::string& error) {
		host = h;
		rt = JS_NewRuntime();
		if (!rt) {
			error = "could not start the JavaScript engine";
			return false;
		}
		JS_SetMemoryLimit(rt, 512u << 20);
		JS_SetMaxStackSize(rt, 384u << 10);
		JS_SetInterruptHandler(rt, interrupt, this);
		JS_SetModuleLoaderFunc(rt, normalize, loadModule, this);
		ctx = JS_NewContext(rt);
		if (!ctx) {
			error = "could not start the JavaScript engine";
			return false;
		}
		JS_SetContextOpaque(ctx, this);

		JSValue global = JS_GetGlobalObject(ctx);
		JSValue hostObj = JS_NewObject(ctx);
		setFn(hostObj, "log", jsLog, 2);
		setFn(hostObj, "now", jsNow, 0);
		setFn(hostObj, "readWeb", jsReadWeb, 1);
		setFn(hostObj, "fetchStart", jsFetchStart, 1);
		setFn(hostObj, "fetchPoll", jsFetchPoll, 1);
		JS_SetPropertyStr(ctx, global, "__host", hostObj);

		std::string text;
		if (!readFile(host.nativeRoot + "/runtime.js", text)) {
			JS_FreeValue(ctx, global);
			error = "could not read " + host.nativeRoot + "/runtime.js";
			return false;
		}
		arm(5000.0);
		JSValue r = JS_Eval(ctx, text.data(), text.size(), "runtime.js", JS_EVAL_TYPE_MODULE);
		disarm();
		if (JS_IsException(r)) {
			error = exceptionText();
			JS_FreeValue(ctx, global);
			return false;
		}
		JS_FreeValue(ctx, r);
		runJobs();

		native = JS_GetPropertyStr(ctx, global, "__native");
		JS_FreeValue(ctx, global);
		if (!JS_IsObject(native)) {
			error = "the runtime did not start";
			return false;
		}
		frameFn = JS_GetPropertyStr(ctx, native, "frame");
		runFn = JS_GetPropertyStr(ctx, native, "run");
		setPixelsFn = JS_GetPropertyStr(ctx, native, "setPixels");
		shaderErrorFn = JS_GetPropertyStr(ctx, native, "shaderError");
		recoverFn = JS_GetPropertyStr(ctx, native, "recover");
		ok = true;
		return true;
	}

	void shutdown() {
		if (ctx) {
			JS_FreeValue(ctx, frameFn);
			JS_FreeValue(ctx, runFn);
			JS_FreeValue(ctx, setPixelsFn);
			JS_FreeValue(ctx, shaderErrorFn);
			JS_FreeValue(ctx, recoverFn);
			JS_FreeValue(ctx, native);
			JS_FreeContext(ctx);
			ctx = nullptr;
		}
		if (rt) {
			JS_FreeRuntime(rt);
			rt = nullptr;
		}
		ok = false;
	}

	void run(const std::string& code) {
		if (!ok)
			return;
		JSValue arg = JS_NewStringLen(ctx, code.data(), code.size());
		arm(2000.0);
		JSValue r = JS_Call(ctx, runFn, native, 1, &arg);
		disarm();
		if (JS_IsException(r))
			log(exceptionText(), true);
		JS_FreeValue(ctx, r);
		JS_FreeValue(ctx, arg);
		runJobs();
	}

	// ------------------------------------------------------------ JS frame result
	double num(JSValueConst v, double def = 0.0) {
		double d = def;
		if (JS_ToFloat64(ctx, &d, v) < 0)
			return def;
		return std::isfinite(d) ? d : def;
	}
	int64_t length(JSValueConst v) {
		int64_t n = 0;
		if (JS_GetLength(ctx, v, &n) < 0)
			return 0;
		return n;
	}

	int renderTarget = 0;
	bool wantPixels = false;

	void readFrame(JSValueConst res) {
		// shaders: [[out, version, frag]]
		JSValue sh = JS_GetPropertyStr(ctx, res, "s");
		int64_t ns = length(sh);
		for (int64_t i = 0; i < ns; i++) {
			JSValue e = JS_GetPropertyUint32(ctx, sh, (uint32_t) i);
			JSValue a = JS_GetPropertyUint32(ctx, e, 0), b = JS_GetPropertyUint32(ctx, e, 1), c = JS_GetPropertyUint32(ctx, e, 2);
			int out = (int) num(a), version = (int) num(b);
			std::string frag = str(ctx, c);
			if (out >= 0 && out < NUM_TARGETS)
				setShader(out, version, frag);
			JS_FreeValue(ctx, a);
			JS_FreeValue(ctx, b);
			JS_FreeValue(ctx, c);
			JS_FreeValue(ctx, e);
		}
		JS_FreeValue(ctx, sh);

		// passes: [[out, version, [[name, kind, ...values]]]]
		passes.clear();
		JSValue ps = JS_GetPropertyStr(ctx, res, "p");
		int64_t np = length(ps);
		for (int64_t i = 0; i < np; i++) {
			JSValue e = JS_GetPropertyUint32(ctx, ps, (uint32_t) i);
			JSValue a = JS_GetPropertyUint32(ctx, e, 0), b = JS_GetPropertyUint32(ctx, e, 1), us = JS_GetPropertyUint32(ctx, e, 2);
			Pass p;
			p.out = (int) num(a);
			p.version = (int) num(b);
			int64_t nu = length(us);
			for (int64_t j = 0; j < nu; j++) {
				JSValue u = JS_GetPropertyUint32(ctx, us, (uint32_t) j);
				int64_t len = length(u);
				JSValue nameV = JS_GetPropertyUint32(ctx, u, 0), kindV = JS_GetPropertyUint32(ctx, u, 1);
				Uniform un;
				un.name = str(ctx, nameV);
				std::string kind = str(ctx, kindV);
				un.kind = kind.empty() ? 'f' : kind[0];
				un.n = 0;
				for (int64_t k = 2; k < len && k < 6; k++) {
					JSValue x = JS_GetPropertyUint32(ctx, u, (uint32_t) k);
					un.v[un.n++] = (float) num(x);
					JS_FreeValue(ctx, x);
				}
				if (un.kind == 't')
					un.tex = (int) un.v[0];
				p.uniforms.push_back(un);
				JS_FreeValue(ctx, nameV);
				JS_FreeValue(ctx, kindV);
				JS_FreeValue(ctx, u);
			}
			if (p.out >= 0 && p.out < NUM_TARGETS)
				passes.push_back(p);
			JS_FreeValue(ctx, a);
			JS_FreeValue(ctx, b);
			JS_FreeValue(ctx, us);
			JS_FreeValue(ctx, e);
		}
		JS_FreeValue(ctx, ps);

		JSValue r = JS_GetPropertyStr(ctx, res, "r");
		renderTarget = (int) num(r, 0);
		JS_FreeValue(ctx, r);
		JSValue o = JS_GetPropertyStr(ctx, res, "o"), os = JS_GetPropertyStr(ctx, res, "os");
		for (int i = 0; i < NUM_OUT; i++) {
			JSValue v = JS_GetPropertyUint32(ctx, o, i), u = JS_GetPropertyUint32(ctx, os, i);
			outVolts[i] = (float) num(v);
			outUsed[i] = JS_ToBool(ctx, u) > 0;
			JS_FreeValue(ctx, v);
			JS_FreeValue(ctx, u);
		}
		JS_FreeValue(ctx, o);
		JS_FreeValue(ctx, os);
		JSValue px = JS_GetPropertyStr(ctx, res, "px");
		wantPixels = JS_ToBool(ctx, px) > 0;
		JS_FreeValue(ctx, px);
	}

	float outVolts[NUM_OUT] = {};
	bool outUsed[NUM_OUT] = {};

	// ------------------------------------------------------------ GL setup
	GLuint compile(GLenum type, const std::string& src, std::string& err) {
		GLuint s = glCreateShader(type);
		const char* p = src.c_str();
		glShaderSource(s, 1, &p, nullptr);
		glCompileShader(s);
		GLint okc = 0;
		glGetShaderiv(s, GL_COMPILE_STATUS, &okc);
		if (!okc) {
			GLint len = 0;
			glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
			std::string info(std::max(1, len), '\0');
			glGetShaderInfoLog(s, len, nullptr, &info[0]);
			err = info.c_str();
			glDeleteShader(s);
			return 0;
		}
		return s;
	}

	std::string header() {
		return glslVersion > 0 ? "#version " + std::to_string(glslVersion) + "\n" : std::string();
	}

	GLuint link(const std::string& frag, std::string& err) {
		GLuint vs = compile(GL_VERTEX_SHADER, header() + VERT_SRC, err);
		if (!vs)
			return 0;
		GLuint fs = compile(GL_FRAGMENT_SHADER, header() + frag, err);
		if (!fs) {
			glDeleteShader(vs);
			return 0;
		}
		GLuint p = glCreateProgram();
		glAttachShader(p, vs);
		glAttachShader(p, fs);
		glBindAttribLocation(p, 0, "position");
		glLinkProgram(p);
		glDeleteShader(vs);
		glDeleteShader(fs);
		GLint okl = 0;
		glGetProgramiv(p, GL_LINK_STATUS, &okl);
		if (!okl) {
			GLint len = 0;
			glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
			std::string info(std::max(1, len), '\0');
			glGetProgramInfoLog(p, len, nullptr, &info[0]);
			err = info.c_str();
			glDeleteProgram(p);
			return 0;
		}
		return p;
	}

	static void texParams(GLenum filter) {
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}

	static void makeTarget(GLuint& tex, GLuint& fbo, int w, int h, GLenum filter) {
		if (!tex)
			glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		texParams(filter);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		if (!fbo)
			glGenFramebuffers(1, &fbo);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
		glViewport(0, 0, w, h);
		glClearColor(0, 0, 0, 0);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	bool setupGl() {
		if (glFailed)
			return false;
		if (glReady)
			return true;
		if (!glLoaded) {
			return false;
		}
		std::string err;
		// GLSL 1.20 (OpenGL 2.1) first, then the oldest dialect
		const int versions[] = {120, 0};
		for (int v : versions) {
			glslVersion = v;
			blitProg = link(BLIT_FRAG, err);
			if (blitProg)
				break;
		}
		if (!blitProg) {
			glFailed = true;
			log("could not compile the display shader: " + err, true);
			return false;
		}
		blitQuad = glGetUniformLocation(blitProg, "quad");
		blitFlip = glGetUniformLocation(blitProg, "flip");
		for (int i = 0; i < 4; i++)
			blitTex[i] = glGetUniformLocation(blitProg, ("tex" + std::to_string(i)).c_str());

		static const float tri[6] = {-2.f, 0.f, 0.f, -2.f, 2.f, 2.f};
		glGenBuffers(1, &vbo);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER, sizeof(tri), tri, GL_STATIC_DRAW);

		const uint8_t zero[4] = {0, 0, 0, 0};
		glGenTextures(1, &black);
		glBindTexture(GL_TEXTURE_2D, black);
		texParams(GL_NEAREST);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, zero);
		glReady = true;
		return true;
	}

	void resize(int nw, int nh) {
		if (nw == w && nh == h)
			return;
		w = nw;
		h = nh;
		for (Target& t : targets) {
			for (int k = 0; k < 2; k++)
				makeTarget(t.tex[k], t.fbo[k], w, h, GL_NEAREST);
			t.drawn = false;
		}
		makeTarget(dispTex, dispFbo, w, h, GL_LINEAR);
	}

	void setShader(int out, int version, const std::string& frag) {
		Target& t = targets[out];
		if (frag.empty()) {
			t.active = false;
			t.version = version;
			if (t.prog)
				glDeleteProgram(t.prog);
			t.prog = 0;
			t.drawn = false;
			// Hydra clears an output that loses its patch
			for (int k = 0; k < 2; k++) {
				glBindFramebuffer(GL_FRAMEBUFFER, t.fbo[k]);
				glClearColor(0, 0, 0, 0);
				glClear(GL_COLOR_BUFFER_BIT);
			}
			return;
		}
		// Hydra writes WebGL shaders; desktop GLSL 1.20 has no precision line
		std::string f = frag;
		for (const char* p : {"precision highp float;", "precision mediump float;", "precision lowp float;"}) {
			size_t at;
			while ((at = f.find(p)) != std::string::npos)
				f.erase(at, strlen(p));
		}
		std::string err;
		GLuint prog = link(f, err);
		if (!prog) {
			// keep the old picture running, like a typo in the browser
			std::string first = err.substr(0, err.find('\n'));
			JSValue args[2] = {JS_NewInt32(ctx, out), JS_NewStringLen(ctx, first.data(), first.size())};
			JSValue r = JS_Call(ctx, shaderErrorFn, native, 2, args);
			JS_FreeValue(ctx, r);
			JS_FreeValue(ctx, args[0]);
			JS_FreeValue(ctx, args[1]);
			return;
		}
		if (t.prog)
			glDeleteProgram(t.prog);
		t.prog = prog;
		t.version = version;
		t.active = true;
		t.locs.clear();
		t.locTime = glGetUniformLocation(prog, "time");
		t.locRes = glGetUniformLocation(prog, "resolution");
		t.locPrev = glGetUniformLocation(prog, "prevBuffer");
	}

	GLint loc(Target& t, const std::string& name) {
		auto it = t.locs.find(name);
		if (it != t.locs.end())
			return it->second;
		GLint l = glGetUniformLocation(t.prog, name.c_str());
		t.locs[name] = l;
		return l;
	}

	GLuint texFor(int id, int self) {
		if (id < 0 || id >= NUM_TARGETS)
			return black;  // camera / video sources: black here
		Target& o = targets[id];
		if (!o.drawn)
			return black;
		// the picture this output finished last (for itself: last frame)
		(void) self;
		return o.tex[o.cur];
	}

	void drawPass(const Pass& p, double time) {
		Target& t = targets[p.out];
		if (!t.active || !t.prog)
			return;
		int next = 1 - t.cur;
		glBindFramebuffer(GL_FRAMEBUFFER, t.fbo[next]);
		glViewport(0, 0, w, h);
		glUseProgram(t.prog);
		if (t.locTime >= 0)
			glUniform1f(t.locTime, (float) time);
		if (t.locRes >= 0)
			glUniform2f(t.locRes, (float) w, (float) h);
		int unit = 0;
		if (t.locPrev >= 0) {
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, t.drawn ? t.tex[t.cur] : black);
			glUniform1i(t.locPrev, 0);
			unit = 1;
		}
		for (const Uniform& u : p.uniforms) {
			GLint l = loc(t, u.name);
			if (l < 0)
				continue;
			if (u.kind == 't') {
				if (unit >= 8)
					continue;
				glActiveTexture(GL_TEXTURE0 + unit);
				glBindTexture(GL_TEXTURE_2D, texFor(u.tex, p.out));
				glUniform1i(l, unit);
				unit++;
			}
			else if (u.kind == 'v') {
				if (u.n >= 4)
					glUniform4f(l, u.v[0], u.v[1], u.v[2], u.v[3]);
				else if (u.n == 3)
					glUniform3f(l, u.v[0], u.v[1], u.v[2]);
				else if (u.n == 2)
					glUniform2f(l, u.v[0], u.v[1]);
				else
					glUniform1f(l, u.v[0]);
			}
			else {
				glUniform1f(l, u.n > 0 ? u.v[0] : 0.f);
			}
		}
		glDrawArrays(GL_TRIANGLES, 0, 3);
		t.cur = next;
		t.drawn = true;
		glActiveTexture(GL_TEXTURE0);
	}

	void composite() {
		glBindFramebuffer(GL_FRAMEBUFFER, dispFbo);
		glViewport(0, 0, w, h);
		glUseProgram(blitProg);
		bool all = renderTarget < 0;
		for (int i = 0; i < 4; i++) {
			int id = all ? i : (i == 0 ? std::max(0, std::min(3, renderTarget)) : 0);
			glActiveTexture(GL_TEXTURE0 + i);
			glBindTexture(GL_TEXTURE_2D, texFor(id, -1));
			if (blitTex[i] >= 0)
				glUniform1i(blitTex[i], i);
		}
		if (blitQuad >= 0)
			glUniform1f(blitQuad, all ? 1.f : 0.f);
		if (blitFlip >= 0)
			glUniform1f(blitFlip, 1.f);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glActiveTexture(GL_TEXTURE0);
	}

	void grab() {
		// a small copy for pixel() and average(), like the browser page's
		int gw = 128;
		int gh = std::max(9, (int) std::round(gw * (double) h / std::max(1, w)));
		if (gw != grabW || gh != grabH) {
			grabW = gw;
			grabH = gh;
			makeTarget(grabTex, grabFbo, gw, gh, GL_LINEAR);
			grabBuf.assign((size_t) gw * gh * 4, 0);
			grabFlip.assign((size_t) gw * gh * 4, 0);
		}
		glBindFramebuffer(GL_FRAMEBUFFER, grabFbo);
		glViewport(0, 0, gw, gh);
		glUseProgram(blitProg);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, dispTex);
		if (blitTex[0] >= 0)
			glUniform1i(blitTex[0], 0);
		if (blitQuad >= 0)
			glUniform1f(blitQuad, 0.f);
		if (blitFlip >= 0)
			glUniform1f(blitFlip, 0.f);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadPixels(0, 0, gw, gh, GL_RGBA, GL_UNSIGNED_BYTE, grabBuf.data());
		// top row first, the way a canvas reads
		size_t row = (size_t) gw * 4;
		for (int y = 0; y < gh; y++)
			memcpy(&grabFlip[(size_t) y * row], &grabBuf[(size_t) (gh - 1 - y) * row], row);
		JSValue args[3] = {JS_NewInt32(ctx, gw), JS_NewInt32(ctx, gh), JS_NewArrayBufferCopy(ctx, grabFlip.data(), grabFlip.size())};
		JSValue r = JS_Call(ctx, setPixelsFn, native, 3, args);
		JS_FreeValue(ctx, r);
		for (JSValue& a : args)
			JS_FreeValue(ctx, a);
	}

	void frame(double dtMs, const RackState& s, int fw, int fh) {
		if (!ok)
			return;
		fw = std::max(16, std::min(2048, fw));
		fh = std::max(16, std::min(2048, fh));

		if (!glLoaded && !glFailed) {
			glLoaded = gl::load(host.getProcAddress);
			if (!glLoaded) {
				glFailed = true;
				log("this graphics driver lacks shaders or framebuffers, so choose the browser renderer", true);
			}
		}
		if (!glLoaded)
			return;
		GlState saved;
		saved.save();
		if (!setupGl()) {
			saved.restore();
			return;
		}
		resize(fw, fh);

		// state: [cv x8, con x8, k x4, bpm, beats, resets]
		JSValue st = JS_NewArray(ctx);
		uint32_t k = 0;
		for (int i = 0; i < NUM_IN; i++)
			JS_SetPropertyUint32(ctx, st, k++, JS_NewFloat64(ctx, s.cv[i]));
		for (int i = 0; i < NUM_IN; i++)
			JS_SetPropertyUint32(ctx, st, k++, JS_NewBool(ctx, s.connected[i]));
		for (int i = 0; i < NUM_KNOB; i++)
			JS_SetPropertyUint32(ctx, st, k++, JS_NewFloat64(ctx, s.knob[i]));
		JS_SetPropertyUint32(ctx, st, k++, JS_NewFloat64(ctx, s.bpm));
		JS_SetPropertyUint32(ctx, st, k++, JS_NewFloat64(ctx, s.beats));
		JS_SetPropertyUint32(ctx, st, k++, JS_NewFloat64(ctx, (double) s.resets));
		JSValue args[4] = {JS_NewFloat64(ctx, dtMs), st, JS_NewInt32(ctx, w), JS_NewInt32(ctx, h)};
		// a frame may take 100 ms at most, so an endless loop can't freeze Rack
		arm(100.0);
		JSValue res = JS_Call(ctx, frameFn, native, 4, args);
		disarm();
		for (JSValue& a : args)
			JS_FreeValue(ctx, a);
		if (JS_IsException(res)) {
			log(exceptionText(), true);
			failedFrames++;
			JSValue hard = JS_NewBool(ctx, failedFrames >= 3);
			arm(100.0);
			JSValue r = JS_Call(ctx, recoverFn, native, 1, &hard);
			disarm();
			JS_FreeValue(ctx, r);
			if (failedFrames >= 3)
				failedFrames = 0;
		}
		else {
			failedFrames = 0;
			readFrame(res);
		}
		JS_FreeValue(ctx, res);
		runJobs();

		glDisable(GL_BLEND);
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glDisable(GL_STENCIL_TEST);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);

		double time = 0.0;
		{
			JSValue g = JS_GetGlobalObject(ctx);
			JSValue t = JS_GetPropertyStr(ctx, g, "time");
			time = num(t);
			JS_FreeValue(ctx, t);
			JS_FreeValue(ctx, g);
		}

		// Hydra draws o0..o3 in order, then the mosh feed is ready for the next frame
		for (const Pass& p : passes)
			if (p.out < NUM_HYDRA_OUTS())
				drawPass(p, time);
		for (const Pass& p : passes)
			if (p.out >= NUM_HYDRA_OUTS())
				drawPass(p, time);
		composite();
		if (wantPixels)
			grab();

		glDisableVertexAttribArray(0);
		saved.restore();

		double now = nowMs();
		frameTimes.push_back(now);
		while (!frameTimes.empty() && frameTimes.front() < now - 1000.0)
			frameTimes.erase(frameTimes.begin());
		fps = (float) frameTimes.size();
	}

	static int NUM_HYDRA_OUTS() {
		return 4;
	}

	void releaseGl() {
		if (!glReady)
			return;
		for (Target& t : targets) {
			glDeleteTextures(2, t.tex);
			glDeleteFramebuffers(2, t.fbo);
			if (t.prog)
				glDeleteProgram(t.prog);
			t = Target();
		}
		if (blitProg)
			glDeleteProgram(blitProg);
		if (vbo)
			glDeleteBuffers(1, &vbo);
		if (black)
			glDeleteTextures(1, &black);
		if (dispTex)
			glDeleteTextures(1, &dispTex);
		if (dispFbo)
			glDeleteFramebuffers(1, &dispFbo);
		if (grabTex)
			glDeleteTextures(1, &grabTex);
		if (grabFbo)
			glDeleteFramebuffers(1, &grabFbo);
		blitProg = vbo = black = dispTex = dispFbo = grabTex = grabFbo = 0;
		grabW = grabH = 0;
		w = h = 0;
		glReady = false;
	}
};

Engine::Engine() : impl(new Impl) {}

Engine::~Engine() {
	impl->shutdown();
}

bool Engine::init(const Host& host, std::string& error) {
	return impl->init(host, error);
}

bool Engine::ready() const {
	return impl->ok;
}

void Engine::run(const std::string& code) {
	impl->run(code);
}

void Engine::frame(double dtMs, const RackState& state, int w, int h) {
	impl->frame(dtMs, state, w, h);
	for (int i = 0; i < NUM_OUT; i++) {
		outVolts[i] = impl->outVolts[i];
		outUsed[i] = impl->outUsed[i];
	}
}

unsigned Engine::displayTexture() const {
	return impl->dispTex;
}

int Engine::displayWidth() const {
	return impl->w;
}

int Engine::displayHeight() const {
	return impl->h;
}

float Engine::fps() const {
	return impl->fps;
}

void Engine::releaseGl() {
	impl->releaseGl();
}

} // namespace nat
