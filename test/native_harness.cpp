// Test for the in-module renderer without Rack: an X11/GLX window (Xvfb works),
// GLEW, the engine, a patch file, N frames, then the picture as a PPM file.
//   native_harness <res dir> <patch.js | -> <frames> <out.ppm> [w h]
#include "../src/native/NativeEngine.hpp"
#define GLEW_STATIC
#define GLEW_NO_GLU
#include <GL/glew.h>
#include <GL/glxew.h>
#include <X11/Xlib.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

static std::string readAll(const std::string& p) {
	std::ifstream f(p, std::ios::binary);
	std::stringstream ss;
	ss << f.rdbuf();
	return ss.str();
}

int main(int argc, char** argv) {
	if (argc < 5) {
		fprintf(stderr, "usage: %s <res dir> <patch.js|-> <frames> <out.ppm> [w h]\n", argv[0]);
		return 2;
	}
	std::string res = argv[1];
	int frames = atoi(argv[3]);
	int W = argc > 6 ? atoi(argv[5]) : 320, H = argc > 6 ? atoi(argv[6]) : 180;

	Display* dpy = XOpenDisplay(nullptr);
	if (!dpy) {
		fprintf(stderr, "no X display\n");
		return 1;
	}
	int attrs[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_RED_SIZE, 8, GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE, 8, None};
	// glXChooseVisual comes from libGL; GLEW's GLX loader needs a context first
	typedef XVisualInfo* (*ChooseVisual)(Display*, int, int*);
	XVisualInfo* vi = ((ChooseVisual) glXGetProcAddress((const GLubyte*) "glXChooseVisual"))(dpy, DefaultScreen(dpy), attrs);
	if (!vi) {
		fprintf(stderr, "no visual\n");
		return 1;
	}
	Window root = RootWindow(dpy, vi->screen);
	XSetWindowAttributes swa = {};
	swa.colormap = XCreateColormap(dpy, root, vi->visual, AllocNone);
	Window win = XCreateWindow(dpy, root, 0, 0, 64, 64, 0, vi->depth, InputOutput, vi->visual, CWColormap, &swa);
	typedef GLXContext (*CreateContext)(Display*, XVisualInfo*, GLXContext, Bool);
	typedef Bool (*MakeCurrent)(Display*, GLXDrawable, GLXContext);
	GLXContext glc = ((CreateContext) glXGetProcAddress((const GLubyte*) "glXCreateContext"))(dpy, vi, nullptr, True);
	((MakeCurrent) glXGetProcAddress((const GLubyte*) "glXMakeCurrent"))(dpy, win, glc);
	glewExperimental = GL_TRUE;
	if (glewInit() != GLEW_OK) {
		fprintf(stderr, "glewInit failed\n");
		return 1;
	}
	fprintf(stderr, "GL %s / %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

	std::map<int, std::string> fetched;
	int nextId = 1;
	nat::Host host;
	host.nativeRoot = res + "/native";
	host.webRoot = res + "/web";
	host.getProcAddress = [](const char* name) { return (void*) glXGetProcAddress((const GLubyte*) name); };
	std::string lastLog;
	bool lastErr = false;
	host.log = [&](const std::string& m, bool e) {
		if (m != lastLog || e != lastErr)
			fprintf(stderr, "[%s] %s\n", e ? "error" : "log", m.c_str());
		lastLog = m;
		lastErr = e;
	};
	// the web: map jsDelivr addresses to local clones (LIBS=dir)
	host.fetchStart = [&](const std::string& url) {
		int id = nextId++;
		const char* libs = getenv("LIBS");
		std::string file;
		if (libs && url.find("Hydra-FCS") != std::string::npos)
			file = std::string(libs) + "/fcs/HydraFCS.js";
		fetched[id] = file;
		return id;
	};
	host.fetchPoll = [&](int id, std::string& out) {
		auto it = fetched.find(id);
		if (it == fetched.end() || it->second.empty()) {
			out = "offline";
			return -1;
		}
		out = readAll(it->second);
		return out.empty() ? -1 : 1;
	};

	nat::Engine eng;
	std::string err;
	if (!eng.init(host, err)) {
		fprintf(stderr, "init failed: %s\n", err.c_str());
		return 1;
	}
	// several patches separated by commas run one after another, like pressing pads
	std::vector<std::string> patches;
	{
		std::string list = argv[2];
		size_t a = 0;
		while (true) {
			size_t b = list.find(',', a);
			patches.push_back(list.substr(a, b == std::string::npos ? std::string::npos : b - a));
			if (b == std::string::npos)
				break;
			a = b + 1;
		}
	}
	nat::RackState st;
	for (int i = 0; i < 4; i++)
		st.knob[i] = getenv("KNOB") ? (float) atof(getenv("KNOB")) : 0.5f;
	for (int i = 0; i < 8; i++)
		st.cv[i] = getenv("CV") ? (float) atof(getenv("CV")) : 2.5f;
	for (const std::string& p : patches) {
		eng.run(p == "-" ? std::string(nat::DEFAULT_CODE) : readAll(p));
		for (int f = 0; f < frames; f++) {
			// keep the engine's own clock moving the way a 60 Hz frame does
			eng.frame(1000.0 / 60.0, st, W, H);
			GLenum e = glGetError();
			if (e != GL_NO_ERROR)
				fprintf(stderr, "GL error 0x%x at frame %d\n", e, f);
		}
	}
	fprintf(stderr, "outs: %.3f %.3f %.3f %.3f (used %d %d %d %d)\n", eng.outVolts[0], eng.outVolts[1], eng.outVolts[2], eng.outVolts[3],
		eng.outUsed[0], eng.outUsed[1], eng.outUsed[2], eng.outUsed[3]);

	int w = eng.displayWidth(), h = eng.displayHeight();
	std::vector<unsigned char> px((size_t) w * h * 4);
	GLuint fbo;
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, eng.displayTexture(), 0);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	FILE* o = fopen(argv[4], "wb");
	fprintf(o, "P6\n%d %d\n255\n", w, h);
	double sum = 0;
	for (int y = h - 1; y >= 0; y--)
		for (int x = 0; x < w; x++) {
			unsigned char* p = &px[((size_t) y * w + x) * 4];
			fwrite(p, 1, 3, o);
			sum += p[0] + p[1] + p[2];
		}
	fclose(o);
	fprintf(stderr, "picture %dx%d mean %.1f\n", w, h, sum / (3.0 * w * h));
	eng.releaseGl();
	return 0;
}
