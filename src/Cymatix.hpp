// Cymatix: plays a Hydra video synth patch (the live-coding language of
// hydra-synth, hydra.ojack.xyz) from VCV Rack, driven by CV.
//
// Two renderers:
// - In the module (the default): the patch runs inside Rack, with hydra-synth's
//   shader generator on a bundled JavaScript engine and OpenGL drawing it in the
//   panel's screen (src/native). No browser and no network server.
// - In the browser: the module serves a page on 127.0.0.1 where the real
//   hydra-synth library renders, for cameras, audio input and datamosh. CV goes
//   to the page about 120 times a second; the page sends back four output
//   voltages and a small preview for the screen.
#pragma once
#include "plugin.hpp"
#include "bridge.hpp"

#include <GLFW/glfw3.h>

namespace {

// ------------------------------------------------------------------ style
// Measured after the Signal Function Set panels (Figtree labels, black plates,
// thin rules, no screws), in a darker matte gray.
const NVGcolor FACE      = nvgRGB(0x2A, 0x2A, 0x2D);
const NVGcolor FACE_EDGE = nvgRGB(0x1E, 0x1E, 0x21);
const NVGcolor INK       = nvgRGB(0xE6, 0xE6, 0xEA);
const NVGcolor INK_SOFT  = nvgRGB(0x8C, 0x8C, 0x96);
const NVGcolor RULE      = nvgRGB(0x4E, 0x4E, 0x56);
const NVGcolor SCREEN    = nvgRGB(0x0B, 0x0B, 0x0D);
const NVGcolor ACCENT    = nvgRGB(0x43, 0xD6, 0xE3);
const NVGcolor ACCENT_LO = nvgRGB(0x24, 0x5E, 0x66);

const float HP = 5.08f;
const float PANEL_H = 128.5f;
const int CONTROL_HP = 12;            // fixed control section
const float CONTROL_W = CONTROL_HP * HP;
const int MIN_HP = 12;
const int DEFAULT_HP = 32;
const int MAX_HP = 96;

const float NVG_EM = 1.2f;            // Figtree: nanovg size per em
const float TYPE_TITLE = 2.71f;
const float TYPE_LABEL = 2.37f;
const float TYPE_NOTE = 2.0f;
const float TITLE_BASELINE = 8.55f;

const float COLS[4] = {9.525f, 23.495f, 37.465f, 51.435f};
const float KNOB_Y = 19.5f;
const float CV_Y[2] = {39.0f, 53.5f};
const float SYNC_Y = 72.5f;
const float OUT_Y = 101.0f;
const float GAP_ROGAN = 9.1f;  // label baseline under the 11.6 mm Davies knob: about 1.6 mm clear above the letters
const float GAP_JACK = 7.3f;   // label baseline under a jack: about 1.6 mm clear between the nut and the letters
const float PLATE_Y0 = 89.5f, PLATE_Y1 = 118.5f;
const float OPEN_X = 44.45f, OPEN_W = 21.0f, OPEN_H = 7.0f;

const int DEFAULT_PORT = 7400;
enum PreviewScale { PREVIEW_FIT, PREVIEW_FILL, PREVIEW_STRETCH };
enum RenderMode { RENDER_MODULE, RENDER_BROWSER };
const int NATIVE_WIDTHS[4] = {320, 640, 960, 1280};

inline NVGcolor PLATE_C() { return nvgRGB(0x12, 0x12, 0x14); }

// Panel themes. Dark is the original look; Light swaps the face, plates and
// type; "Follow Rack" uses Rack's own "Use dark panels" setting.
// The preview screens stay dark in both, the way a display would.
enum PanelTheme { THEME_DARK, THEME_LIGHT, THEME_RACK };
struct Palette {
	NVGcolor face, faceEdge, ink, inkSoft, rule, plate, plateHover, meterBg, padStored, padEmptyInk;
	const char* mainSvg;
	const char* scenesSvg;
};
inline const Palette& palette(bool light) {
	static const Palette dark = {
		FACE, FACE_EDGE, INK, INK_SOFT, RULE,
		nvgRGB(0x12, 0x12, 0x14), nvgRGB(0x1C, 0x1C, 0x20), nvgRGB(0x26, 0x26, 0x2A),
		nvgRGB(0x6A, 0x6A, 0x74), nvgRGB(0x5A, 0x5A, 0x62),
		"res/Cymatix.svg", "res/Scenes.svg"};
	static const Palette lite = {
		nvgRGB(0xDE, 0xDE, 0xE1), nvgRGB(0xB4, 0xB4, 0xBA), nvgRGB(0x1C, 0x1C, 0x1F), nvgRGB(0x62, 0x62, 0x6A), nvgRGB(0xA0, 0xA0, 0xA8),
		nvgRGB(0xC9, 0xC9, 0xCE), nvgRGB(0xBD, 0xBD, 0xC3), nvgRGB(0xAA, 0xAA, 0xB1),
		nvgRGB(0x70, 0x70, 0x7A), nvgRGB(0x8A, 0x8A, 0x92),
		"res/Cymatix-light.svg", "res/Scenes-light.svg"};
	return light ? lite : dark;
}
inline bool themeIsLight(int theme) {
	return theme == THEME_LIGHT || (theme == THEME_RACK && !settings::preferDarkPanels);
}
const std::vector<std::string> THEME_NAMES = {"Dark", "Light", "Follow Rack's panel setting"};

} // namespace

// ------------------------------------------------------------------ module

struct Cymatix : Module {
	enum ParamId {
		ENUMS(KNOB_PARAMS, hb::NUM_KNOB),
		PARAMS_LEN
	};
	enum InputId {
		ENUMS(CV_INPUTS, hb::NUM_IN),
		CLK_INPUT,
		RST_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		ENUMS(OUT_OUTPUTS, hb::NUM_OUT),
		OUTPUTS_LEN
	};
	enum LightId {
		LINK_LIGHT,
		LIGHTS_LEN
	};

	hb::Bridge bridge;
	int width = DEFAULT_HP;
	int preferredPort = DEFAULT_PORT;
	bool smoothOutputs = true;
	int ppqn = 1;
	int previewScale = PREVIEW_FIT;
	int panelTheme = THEME_DARK;
	int previewWidth = -1;  // -1 = Auto: match the screen's real pixel width

	dsp::SchmittTrigger clkTrig, rstTrig;
	double samplesSinceClock = 0.0;
	double clockPeriod = 0.0;   // samples between pulses
	uint64_t pulses = 0;
	float outState[hb::NUM_OUT] = {};
	dsp::ClockDivider lightDivider;

	Cymatix() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int i = 0; i < hb::NUM_KNOB; i++)
			configParam(KNOB_PARAMS + i, 0.f, 1.f, 0.5f, string::f("Knob %d (knob(%d) in Cymatix)", i + 1, i + 1), "%", 0.f, 100.f);
		for (int i = 0; i < hb::NUM_IN; i++)
			configInput(CV_INPUTS + i, string::f("CV %d (cv(%d), uni(%d), bi(%d) in Cymatix)", i + 1, i + 1, i + 1, i + 1));
		configInput(CLK_INPUT, "Clock (sets Cymatix bpm, beat())");
		configInput(RST_INPUT, "Reset (Cymatix time and beats to 0)");
		for (int i = 0; i < hb::NUM_OUT; i++)
			configOutput(OUT_OUTPUTS + i, string::f("Out %d (outUni/outBi(%d, ...) in Cymatix)", i + 1, i + 1));
		configLight(LINK_LIGHT, "Visualizer running");
		lightDivider.setDivision(512);
	}

	~Cymatix() {
		bridge.stop();
	}

	// In the module: the panel's screen widget runs the patch and sets these.
	std::atomic<bool> nativeRunning{false};
	std::atomic<float> nativeFps{0.f};
	int nativeRes = 1;  // index into NATIVE_WIDTHS
	bool added = false;

	// "Open in browser" is a toggle. The module always draws the patch itself,
	// except while a browser page is connected; when the last tab closes, the
	// toggle turns itself off and the local server stops.
	int renderMode = RENDER_MODULE;      // RENDER_BROWSER while the toggle is on
	double browserOnSince = 0.0;
	double lastPageSeen = -1.0;           // -1 until a page connects
	static constexpr double TAB_CLOSED_GRACE = 3.0;   // a reload doesn't count as closing
	static constexpr double PAGE_WAIT = 90.0;         // no page at all: give up

	/** A browser page is connected and draws the patch. */
	bool browserLive() {
		return renderMode == RENDER_BROWSER && bridge.clients.load() > 0;
	}

	bool live() {
		return browserLive() || nativeRunning.load();
	}

	void setRenderMode(int mode) {
		renderMode = mode;
		browserOnSince = system::getTime();
		lastPageSeen = -1.0;
		if (!added)
			return;
		if (mode == RENDER_BROWSER && !bridge.running.load())
			startBridge();
		else if (mode == RENDER_MODULE)
			bridge.stop();
	}

	void openInBrowser() {
		if (renderMode != RENDER_BROWSER || !bridge.running.load())
			setRenderMode(RENDER_BROWSER);
		system::openBrowser(url());
	}

	/** Called from the UI every frame: turns the toggle off once the tab is closed. */
	void updateBrowserToggle() {
		if (renderMode != RENDER_BROWSER)
			return;
		double now = system::getTime();
		if (bridge.clients.load() > 0) {
			lastPageSeen = now;
			return;
		}
		bool closed = lastPageSeen >= 0.0 && now - lastPageSeen > TAB_CLOSED_GRACE;
		bool neverCame = lastPageSeen < 0.0 && now - browserOnSince > PAGE_WAIT;
		if (closed || neverCame)
			setRenderMode(RENDER_MODULE);
	}

	void startBridge() {
		bridge.webRoot = asset::plugin(pluginInstance, "res/web");
		if (previewWidth >= 0)
			bridge.previewWidth = previewWidth;
		if (!bridge.start(preferredPort))
			WARN("Cymatix: could not open a local port from %d", preferredPort);
		else
			INFO("Cymatix: visualizer at http://127.0.0.1:%d/", bridge.port.load());
	}

	void onAdd(const AddEvent& e) override {
		added = true;
		// the server runs only while "Open in browser" is on
		if (renderMode == RENDER_BROWSER)
			startBridge();
	}

	void onRemove(const RemoveEvent& e) override {
		added = false;
		bridge.stop();
	}

	void onReset(const ResetEvent& e) override {
		Module::onReset(e);
		smoothOutputs = true;
		ppqn = 1;
	}

	void process(const ProcessArgs& args) override {
		for (int i = 0; i < hb::NUM_IN; i++) {
			bridge.cv[i].store(inputs[CV_INPUTS + i].getVoltage(), std::memory_order_relaxed);
			bridge.cvConnected[i].store(inputs[CV_INPUTS + i].isConnected(), std::memory_order_relaxed);
		}
		for (int i = 0; i < hb::NUM_KNOB; i++)
			bridge.knob[i].store(params[KNOB_PARAMS + i].getValue(), std::memory_order_relaxed);

		// Clock: measure the period between pulses for bpm and a running beat count.
		samplesSinceClock += 1.0;
		if (rstTrig.process(inputs[RST_INPUT].getVoltage(), 0.1f, 1.f)) {
			pulses = 0;
			samplesSinceClock = 0.0;
			bridge.resets.fetch_add(1);
		}
		if (inputs[CLK_INPUT].isConnected()) {
			if (clkTrig.process(inputs[CLK_INPUT].getVoltage(), 0.1f, 1.f)) {
				if (pulses > 0 && samplesSinceClock < args.sampleRate * 8.0)
					clockPeriod = samplesSinceClock;
				pulses++;
				samplesSinceClock = 0.0;
			}
			double ppb = std::max(1, ppqn);
			if (clockPeriod > 0.0 && samplesSinceClock < args.sampleRate * 8.0) {
				double frac = std::min(samplesSinceClock / clockPeriod, 0.999);
				double count = pulses > 0 ? (double) (pulses - 1) : 0.0;
				bridge.beats.store((count + frac) / ppb, std::memory_order_relaxed);
				bridge.bpm.store((float) (60.0 * args.sampleRate / (clockPeriod * ppb)), std::memory_order_relaxed);
			}
			else {
				bridge.beats.store(pulses > 0 ? (double) (pulses - 1) / ppb : 0.0, std::memory_order_relaxed);
				if (samplesSinceClock >= args.sampleRate * 8.0)
					bridge.bpm.store(0.f, std::memory_order_relaxed);  // clock stopped
			}
		}
		else {
			bridge.bpm.store(0.f, std::memory_order_relaxed);
			clockPeriod = 0.0;
		}

		// Outputs from the page arrive at the page's frame rate, so smooth the steps.
		float k = smoothOutputs ? 1.f - std::exp(-args.sampleTime / 0.006f) : 1.f;
		for (int i = 0; i < hb::NUM_OUT; i++) {
			float target = bridge.out[i].load(std::memory_order_relaxed);
			outState[i] += (target - outState[i]) * k;
			outputs[OUT_OUTPUTS + i].setVoltage(outState[i]);
		}

		if (lightDivider.process())
			lights[LINK_LIGHT].setBrightness(live() ? 1.f : 0.f);
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "width", json_integer(width));
		json_object_set_new(rootJ, "port", json_integer(preferredPort));
		json_object_set_new(rootJ, "smoothOutputs", json_boolean(smoothOutputs));
		json_object_set_new(rootJ, "ppqn", json_integer(ppqn));
		json_object_set_new(rootJ, "preview", json_integer(previewWidth));
		json_object_set_new(rootJ, "previewScale", json_integer(previewScale));
		json_object_set_new(rootJ, "theme", json_integer(panelTheme));
		json_object_set_new(rootJ, "nativeRes", json_integer(nativeRes));
		std::string code = bridge.getCode();
		json_object_set_new(rootJ, "code", json_stringn(code.data(), code.size()));
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (json_t* j = json_object_get(rootJ, "width"))
			width = clamp((int) json_integer_value(j), MIN_HP, MAX_HP);
		if (json_t* j = json_object_get(rootJ, "port"))
			preferredPort = clamp((int) json_integer_value(j), 1024, 65000);
		if (json_t* j = json_object_get(rootJ, "smoothOutputs"))
			smoothOutputs = json_boolean_value(j);
		if (json_t* j = json_object_get(rootJ, "ppqn"))
			ppqn = clamp((int) json_integer_value(j), 1, 96);
		if (json_t* j = json_object_get(rootJ, "previewScale"))
			previewScale = clamp((int) json_integer_value(j), 0, 2);
		if (json_t* j = json_object_get(rootJ, "theme"))
			panelTheme = clamp((int) json_integer_value(j), 0, 2);
		if (json_t* j = json_object_get(rootJ, "nativeRes"))
			nativeRes = clamp((int) json_integer_value(j), 0, 3);
		// "preview" replaced "previewWidth" when Auto came in; older patches get Auto.
		if (json_t* j = json_object_get(rootJ, "preview")) {
			previewWidth = clamp((int) json_integer_value(j), -1, hb::MAX_PREVIEW);
			if (previewWidth >= 0)
				bridge.previewWidth = previewWidth;
		}
		if (json_t* j = json_object_get(rootJ, "code"))
			bridge.setCode(std::string(json_string_value(j) ? json_string_value(j) : "", json_string_length(j)));
	}

	std::string url() {
		int p = bridge.port.load();
		return string::f("http://127.0.0.1:%d/", p ? p : preferredPort);
	}
};

// ------------------------------------------------------------------ drawing helpers

inline std::shared_ptr<window::Font> font(const char* name) {
	return APP->window->loadFont(asset::plugin(pluginInstance, std::string("res/fonts/") + name));
}

inline void text(NVGcontext* vg, std::shared_ptr<window::Font> f, float sizeMm, NVGcolor c, int align, float xMm, float yMm, const std::string& s) {
	if (!f)
		return;
	nvgFontFaceId(vg, f->handle);
	nvgFontSize(vg, mm2px(sizeMm * NVG_EM));
	nvgFillColor(vg, c);
	nvgTextAlign(vg, align | NVG_ALIGN_BASELINE);
	nvgText(vg, mm2px(xMm), mm2px(yMm), s.c_str(), nullptr);
}

