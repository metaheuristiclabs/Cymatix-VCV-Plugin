// Cymatix in-module renderer.
//
// Runs a Hydra patch inside Rack with no browser: QuickJS (bundled, MIT)
// runs res/native/runtime.js, which builds the shaders with hydra-synth's own
// generator code, and this file draws them with OpenGL into textures that the
// panel shows with NanoVG.
//
// No Rack dependency, so it can be tested on its own. Every call must come
// from the thread that owns the OpenGL context (Rack's UI thread).
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nat {

static const int NUM_IN = 8;
static const int NUM_KNOB = 4;
static const int NUM_OUT = 4;
static const int NUM_TARGETS = 5;  // o0..o3 and the hidden mosh feed

struct Host {
	/** Looks up an OpenGL function in the current context (glfwGetProcAddress in Rack). */
	std::function<void*(const char* name)> getProcAddress;
	/** Folder holding runtime.js and hydra-synth/ */
	std::string nativeRoot;
	/** Folder holding the libraries loadScript('name.js') may run (res/web) */
	std::string webRoot;
	/** Status line: "ran all" or an error. */
	std::function<void(const std::string& msg, bool isError)> log;
	/** Start fetching an https address; returns an id. */
	std::function<int(const std::string& url)> fetchStart;
	/** 0 while waiting, 1 with the text, -1 with an error message. */
	std::function<int(int id, std::string& textOrError)> fetchPoll;
};

struct RackState {
	float cv[NUM_IN] = {};
	bool connected[NUM_IN] = {};
	float knob[NUM_KNOB] = {};
	float bpm = 0.f;
	double beats = 0.0;
	uint32_t resets = 0;
};

struct Engine {
	Engine();
	~Engine();

	/** Starts QuickJS and loads the runtime. Needs no OpenGL. */
	bool init(const Host& host, std::string& error);
	bool ready() const;

	/** Runs a whole patch, the way Ctrl+Shift+Enter does in the browser. */
	void run(const std::string& code);

	/** One frame: steps the patch and renders it at w x h pixels.
	Needs the OpenGL context to be current. */
	void frame(double dtMs, const RackState& state, int w, int h);

	/** Output voltages the patch set with outUni/outBi/..., and which are in use. */
	float outVolts[NUM_OUT] = {};
	bool outUsed[NUM_OUT] = {};

	/** The finished picture: an OpenGL texture, bottom row first. 0 before the first frame. */
	unsigned displayTexture() const;
	int displayWidth() const;
	int displayHeight() const;

	/** Frames per second measured over the last second. */
	float fps() const;

	/** Frees the OpenGL objects (call with the context current, before the context goes away). */
	void releaseGl();

	struct Impl;
	std::unique_ptr<Impl> impl;
};

/** The default patch for a new module. */
extern const char* DEFAULT_CODE;

} // namespace nat
