// Hydra: runs a Hydra (hydra.ojack.xyz) video synth patch from VCV Rack.
//
// The module serves a visualizer page on 127.0.0.1 and opens it in the
// browser, where the real hydra-synth library renders. CV goes to the page
// about 120 times a second; the page sends back four output voltages and a
// small preview, which is drawn in the resizable screen on the panel.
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
const float GAP_ROGAN = 7.6f;  // label gap under the 11.6 mm Davies knob
const float GAP_JACK = 5.8f;
const float PLATE_Y0 = 89.5f, PLATE_Y1 = 118.5f;
const float OPEN_X = 44.45f, OPEN_W = 21.0f, OPEN_H = 7.0f;

const int DEFAULT_PORT = 7400;

NVGcolor PLATE_C() { return nvgRGB(0x12, 0x12, 0x14); }

} // namespace

// ------------------------------------------------------------------ module

struct Hydra : Module {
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
	int previewWidth = 256;

	dsp::SchmittTrigger clkTrig, rstTrig;
	double samplesSinceClock = 0.0;
	double clockPeriod = 0.0;   // samples between pulses
	uint64_t pulses = 0;
	float outState[hb::NUM_OUT] = {};
	dsp::ClockDivider lightDivider;

	Hydra() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int i = 0; i < hb::NUM_KNOB; i++)
			configParam(KNOB_PARAMS + i, 0.f, 1.f, 0.5f, string::f("Knob %d (knob(%d) in Hydra)", i + 1, i + 1), "%", 0.f, 100.f);
		for (int i = 0; i < hb::NUM_IN; i++)
			configInput(CV_INPUTS + i, string::f("CV %d (cv(%d), uni(%d), bi(%d) in Hydra)", i + 1, i + 1, i + 1, i + 1));
		configInput(CLK_INPUT, "Clock (sets Hydra bpm, beat())");
		configInput(RST_INPUT, "Reset (Hydra time and beats to 0)");
		for (int i = 0; i < hb::NUM_OUT; i++)
			configOutput(OUT_OUTPUTS + i, string::f("Out %d (outUni/outBi(%d, ...) in Hydra)", i + 1, i + 1));
		configLight(LINK_LIGHT, "Visualizer connected");
		lightDivider.setDivision(512);
	}

	~Hydra() {
		bridge.stop();
	}

	void startBridge() {
		bridge.webRoot = asset::plugin(pluginInstance, "res/web");
		bridge.previewWidth = previewWidth;
		if (!bridge.start(preferredPort))
			WARN("Hydra: could not open a local port from %d", preferredPort);
		else
			INFO("Hydra: visualizer at http://127.0.0.1:%d/", bridge.port.load());
	}

	void onAdd(const AddEvent& e) override {
		startBridge();
	}

	void onRemove(const RemoveEvent& e) override {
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
			lights[LINK_LIGHT].setBrightness(bridge.clients.load() > 0 ? 1.f : 0.f);
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "width", json_integer(width));
		json_object_set_new(rootJ, "port", json_integer(preferredPort));
		json_object_set_new(rootJ, "smoothOutputs", json_boolean(smoothOutputs));
		json_object_set_new(rootJ, "ppqn", json_integer(ppqn));
		json_object_set_new(rootJ, "previewWidth", json_integer(previewWidth));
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
		if (json_t* j = json_object_get(rootJ, "previewWidth")) {
			previewWidth = clamp((int) json_integer_value(j), 0, 512);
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

static std::shared_ptr<window::Font> font(const char* name) {
	return APP->window->loadFont(asset::plugin(pluginInstance, std::string("res/fonts/") + name));
}

static void text(NVGcontext* vg, std::shared_ptr<window::Font> f, float sizeMm, NVGcolor c, int align, float xMm, float yMm, const std::string& s) {
	if (!f)
		return;
	nvgFontFaceId(vg, f->handle);
	nvgFontSize(vg, mm2px(sizeMm * NVG_EM));
	nvgFillColor(vg, c);
	nvgTextAlign(vg, align | NVG_ALIGN_BASELINE);
	nvgText(vg, mm2px(xMm), mm2px(yMm), s.c_str(), nullptr);
}

// The faceplate: control section art from res/Hydra.svg, the extension drawn
// to match, and all labels in Figtree (Rack ignores <text> in panel SVGs).
struct HydraPanel : Widget {
	Hydra* module = nullptr;
	widget::SvgWidget* art = nullptr;

	HydraPanel() {
		art = new widget::SvgWidget;
		art->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Hydra.svg")));
		addChild(art);
	}

	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		// extension background behind the screen
		nvgBeginPath(vg);
		nvgRect(vg, 0, 0, box.size.x, box.size.y);
		nvgFillColor(vg, FACE);
		nvgFill(vg);

		Widget::draw(args);  // SVG art for the control section

		// a hairline edge so neighbouring dark modules stay apart
		nvgBeginPath(vg);
		nvgRect(vg, 0.5f, 0.5f, box.size.x - 1.f, box.size.y - 1.f);
		nvgStrokeColor(vg, FACE_EDGE);
		nvgStrokeWidth(vg, 1.f);
		nvgStroke(vg);

		auto bold = font("Figtree-ExtraBold.ttf");
		auto semi = font("Figtree-SemiBold.ttf");
		auto reg = font("Figtree-Regular.ttf");

		text(vg, bold, TYPE_TITLE, INK, NVG_ALIGN_LEFT, HP, TITLE_BASELINE, "HYDRA");

		for (int i = 0; i < 4; i++)
			text(vg, reg, TYPE_LABEL, INK, NVG_ALIGN_CENTER, COLS[i], KNOB_Y + GAP_ROGAN, string::f("K%d", i + 1));
		for (int r = 0; r < 2; r++)
			for (int i = 0; i < 4; i++)
				text(vg, reg, TYPE_LABEL, INK, NVG_ALIGN_CENTER, COLS[i], CV_Y[r] + GAP_JACK, string::f("CV %d", r * 4 + i + 1));
		text(vg, reg, TYPE_LABEL, INK, NVG_ALIGN_CENTER, COLS[0], SYNC_Y + GAP_JACK, "CLK");
		text(vg, reg, TYPE_LABEL, INK, NVG_ALIGN_CENTER, COLS[1], SYNC_Y + GAP_JACK, "RST");
		for (int i = 0; i < 4; i++)
			text(vg, reg, TYPE_LABEL, INK, NVG_ALIGN_CENTER, COLS[i], OUT_Y + GAP_JACK, string::f("OUT %d", i + 1));

		// address of the visualizer page, under the OPEN button
		std::string addr = module ? string::f("127.0.0.1:%d", module->bridge.port.load() ? module->bridge.port.load() : module->preferredPort)
		                          : string::f("127.0.0.1:%d", DEFAULT_PORT);
		text(vg, reg, TYPE_NOTE, INK_SOFT, NVG_ALIGN_CENTER, OPEN_X, SYNC_Y + GAP_JACK, addr);
		text(vg, reg, TYPE_NOTE, INK_SOFT, NVG_ALIGN_CENTER, CONTROL_W / 2.f, 124.6f, "powered by hydra-synth");
	}
};

// Thin meters under the output jacks.
struct OutMeters : TransparentWidget {
	Hydra* module = nullptr;
	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1)
			return;
		NVGcontext* vg = args.vg;
		for (int i = 0; i < hb::NUM_OUT; i++) {
			float cx = mm2px(COLS[i]);
			float w = mm2px(9.f), h = mm2px(1.0f);
			float y = mm2px(OUT_Y + GAP_JACK + 3.6f);
			nvgBeginPath(vg);
			nvgRoundedRect(vg, cx - w / 2, y, w, h, h / 2);
			nvgFillColor(vg, nvgRGB(0x26, 0x26, 0x2A));
			nvgFill(vg);
			if (!module)
				continue;
			float v = clamp(module->outState[i] / 10.f, -1.f, 1.f);
			nvgBeginPath(vg);
			if (v >= 0)
				nvgRect(vg, cx, y, w / 2 * v, h);
			else
				nvgRect(vg, cx + w / 2 * v, y, -w / 2 * v, h);
			nvgFillColor(vg, ACCENT);
			nvgFill(vg);
		}
		Widget::drawLayer(args, layer);
	}
};

struct OpenButton : OpaqueWidget {
	Hydra* module = nullptr;
	bool hovered = false;

	void onEnter(const EnterEvent& e) override { hovered = true; }
	void onLeave(const LeaveEvent& e) override { hovered = false; }

	void onButton(const ButtonEvent& e) override {
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
			if (module)
				system::openBrowser(module->url());
			e.consume(this);
		}
		OpaqueWidget::onButton(e);
	}

	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, mm2px(1.35f));
		nvgFillColor(vg, hovered ? nvgRGB(0x1C, 0x1C, 0x20) : PLATE_C());
		nvgFill(vg);
		nvgStrokeColor(vg, hovered ? ACCENT : RULE);
		nvgStrokeWidth(vg, mm2px(0.169f));
		nvgStroke(vg);
		auto semi = font("Figtree-SemiBold.ttf");
		if (semi) {
			nvgFontFaceId(vg, semi->handle);
			nvgFontSize(vg, mm2px(TYPE_LABEL * NVG_EM));
			nvgFillColor(vg, INK);
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgText(vg, box.size.x / 2 + mm2px(1.2f), box.size.y / 2, "OPEN", nullptr);
		}
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1) {
			// connection dot, glowing when a page is connected
			bool on = module && module->bridge.clients.load() > 0;
			float r = mm2px(0.9f);
			float cx = mm2px(3.2f), cy = box.size.y / 2;
			nvgBeginPath(args.vg);
			nvgCircle(args.vg, cx, cy, r);
			nvgFillColor(args.vg, on ? ACCENT : ACCENT_LO);
			nvgFill(args.vg);
			if (on) {
				NVGpaint glow = nvgRadialGradient(args.vg, cx, cy, r, r * 3.5f, nvgTransRGBA(ACCENT, 90), nvgTransRGBA(ACCENT, 0));
				nvgBeginPath(args.vg);
				nvgCircle(args.vg, cx, cy, r * 3.5f);
				nvgFillPaint(args.vg, glow);
				nvgFill(args.vg);
			}
		}
		OpaqueWidget::drawLayer(args, layer);
	}
};

// The resizable preview screen.
struct PreviewScreen : OpaqueWidget {
	Hydra* module = nullptr;
	hb::Frame frame;
	int image = -1;
	int imageW = 0, imageH = 0;
	bool dirty = false;
	NVGcontext* imageVg = nullptr;

	~PreviewScreen() {
		if (image >= 0 && imageVg)
			nvgDeleteImage(imageVg, image);
	}

	void step() override {
		if (module && module->bridge.copyFrame(frame, frame.serial))
			dirty = true;
		OpaqueWidget::step();
	}

	void onButton(const ButtonEvent& e) override {
		// double-click the screen to open the full visualizer
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && module) {
			double now = system::getTime();
			if (now - lastClick < 0.35)
				system::openBrowser(module->url());
			lastClick = now;
		}
		OpaqueWidget::onButton(e);
	}
	double lastClick = 0.0;

	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, mm2px(1.27f));
		nvgFillColor(vg, SCREEN);
		nvgFill(vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) {
			OpaqueWidget::drawLayer(args, layer);
			return;
		}
		NVGcontext* vg = args.vg;
		bool connected = module && module->bridge.clients.load() > 0;
		if (connected && frame.w > 0) {
			if (image >= 0 && (imageW != frame.w || imageH != frame.h || imageVg != vg)) {
				if (imageVg)
					nvgDeleteImage(imageVg, image);
				image = -1;
			}
			if (image < 0) {
				image = nvgCreateImageRGBA(vg, frame.w, frame.h, 0, frame.rgba.data());
				imageW = frame.w;
				imageH = frame.h;
				imageVg = vg;
				dirty = false;
			}
			else if (dirty) {
				nvgUpdateImage(vg, image, frame.rgba.data());
				dirty = false;
			}
			// contain the frame in the screen, letterboxed
			float pad = mm2px(0.6f);
			float bw = box.size.x - 2 * pad, bh = box.size.y - 2 * pad;
			float scale = std::min(bw / imageW, bh / imageH);
			float w = imageW * scale, h = imageH * scale;
			float x = pad + (bw - w) / 2, y = pad + (bh - h) / 2;
			NVGpaint p = nvgImagePattern(vg, x, y, w, h, 0.f, image, 1.f);
			nvgBeginPath(vg);
			nvgRect(vg, x, y, w, h);
			nvgFillPaint(vg, p);
			nvgFill(vg);
		}
		else {
			auto semi = font("Figtree-SemiBold.ttf");
			auto reg = font("Figtree-Regular.ttf");
			float cx = box.size.x / 2, cy = box.size.y / 2;
			if (semi && reg && box.size.x > mm2px(20.f)) {
				nvgFontFaceId(vg, semi->handle);
				nvgFontSize(vg, mm2px(TYPE_LABEL * NVG_EM));
				nvgFillColor(vg, INK);
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
				nvgText(vg, cx, cy - mm2px(2.f), module ? "Press OPEN to start the visualizer" : "hydra", nullptr);
				nvgFontFaceId(vg, reg->handle);
				nvgFontSize(vg, mm2px(TYPE_NOTE * NVG_EM));
				nvgFillColor(vg, INK_SOFT);
				std::string sub = module ? module->url() : "live-coded video in the rack";
				nvgText(vg, cx, cy + mm2px(2.6f), sub.c_str(), nullptr);
			}
		}
		// status line
		if (module && connected) {
			auto reg = font("Figtree-Regular.ttf");
			if (reg) {
				nvgFontFaceId(vg, reg->handle);
				nvgFontSize(vg, mm2px(1.7f * NVG_EM));
				nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
				nvgFillColor(vg, nvgTransRGBA(INK, 150));
				int n = module->bridge.clients.load();
				std::string s = string::f("%d page%s  %.0f fps", n, n == 1 ? "" : "s", module->bridge.pageFps.load());
				float bpm = module->bridge.bpm.load();
				if (bpm > 0.f)
					s += string::f("  %.1f bpm", bpm);
				nvgText(vg, mm2px(1.8f), box.size.y - mm2px(1.8f), s.c_str(), nullptr);
			}
		}
		OpaqueWidget::drawLayer(args, layer);
	}
};

struct ResizeHandle : OpaqueWidget {
	Hydra* module = nullptr;
	Vec dragPos;
	Rect originalBox;

	ResizeHandle() {
		box.size = Vec(RACK_GRID_WIDTH * 1, RACK_GRID_HEIGHT);
	}

	void onDragStart(const DragStartEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT)
			return;
		dragPos = APP->scene->rack->getMousePos();
		ModuleWidget* mw = getAncestorOfType<ModuleWidget>();
		originalBox = mw->box;
	}

	void onDragMove(const DragMoveEvent& e) override {
		ModuleWidget* mw = getAncestorOfType<ModuleWidget>();
		Vec newDragPos = APP->scene->rack->getMousePos();
		Rect newBox = originalBox;
		Rect oldBox = mw->box;
		newBox.size.x += newDragPos.x - dragPos.x;
		newBox.size.x = clamp(newBox.size.x, MIN_HP * RACK_GRID_WIDTH, MAX_HP * RACK_GRID_WIDTH);
		newBox.size.x = std::round(newBox.size.x / RACK_GRID_WIDTH) * RACK_GRID_WIDTH;
		mw->box = newBox;
		if (!APP->scene->rack->requestModulePos(mw, newBox.pos))
			mw->box = oldBox;
		if (module)
			module->width = (int) std::round(mw->box.size.x / RACK_GRID_WIDTH);
	}

	void draw(const DrawArgs& args) override {
		for (float x = 5.f; x <= 9.f; x += 4.f) {
			nvgBeginPath(args.vg);
			nvgMoveTo(args.vg, x + 0.5f, box.size.y / 2 - 14.f);
			nvgLineTo(args.vg, x + 0.5f, box.size.y / 2 + 14.f);
			nvgStrokeWidth(args.vg, 1.f);
			nvgStrokeColor(args.vg, RULE);
			nvgStroke(args.vg);
		}
	}
};

// Davies 1900H style knob, drawn for this plugin (tools/make_knob.py):
// static skirt, turning fluted cap with the white line, static highlight.
struct HydraKnob : app::SvgKnob {
	widget::SvgWidget* bg;
	widget::SvgWidget* fg;

	HydraKnob() {
		minAngle = -0.83f * M_PI;
		maxAngle = 0.83f * M_PI;
		bg = new widget::SvgWidget;
		fb->addChildBelow(bg, tw);
		fg = new widget::SvgWidget;
		fb->addChildAbove(fg, tw);
		setSvg(Svg::load(asset::plugin(pluginInstance, "res/knob/Davies.svg")));
		bg->setSvg(Svg::load(asset::plugin(pluginInstance, "res/knob/Davies_bg.svg")));
		fg->setSvg(Svg::load(asset::plugin(pluginInstance, "res/knob/Davies_fg.svg")));
		shadow->opacity = 0.35f;
	}
};

struct HydraWidget : ModuleWidget {
	HydraPanel* panel;
	PreviewScreen* screen;
	ResizeHandle* handle;

	HydraWidget(Hydra* module) {
		setModule(module);
		box.size = Vec(RACK_GRID_WIDTH * (module ? module->width : DEFAULT_HP), RACK_GRID_HEIGHT);

		panel = new HydraPanel;
		panel->module = module;
		panel->box.size = box.size;
		addChild(panel);

		screen = new PreviewScreen;
		screen->module = module;
		addChild(screen);

		for (int i = 0; i < hb::NUM_KNOB; i++)
			addParam(createParamCentered<HydraKnob>(mm2px(Vec(COLS[i], KNOB_Y)), module, Hydra::KNOB_PARAMS + i));
		for (int r = 0; r < 2; r++)
			for (int i = 0; i < 4; i++)
				addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[i], CV_Y[r])), module, Hydra::CV_INPUTS + r * 4 + i));
		addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[0], SYNC_Y)), module, Hydra::CLK_INPUT));
		addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[1], SYNC_Y)), module, Hydra::RST_INPUT));
		for (int i = 0; i < hb::NUM_OUT; i++)
			addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[i], OUT_Y)), module, Hydra::OUT_OUTPUTS + i));

		OpenButton* open = new OpenButton;
		open->module = module;
		open->box.size = mm2px(Vec(OPEN_W, OPEN_H));
		open->box.pos = mm2px(Vec(OPEN_X - OPEN_W / 2, SYNC_Y - OPEN_H / 2));
		addChild(open);

		OutMeters* meters = new OutMeters;
		meters->module = module;
		meters->box.size = mm2px(Vec(CONTROL_W, PANEL_H));
		addChild(meters);

		handle = new ResizeHandle;
		handle->module = module;
		addChild(handle);
		layout();
	}

	void layout() {
		panel->box.size = box.size;
		float x0 = mm2px(CONTROL_W), x1 = box.size.x - mm2px(HP);
		float y0 = mm2px(HP), y1 = box.size.y - mm2px(HP);
		screen->box.pos = Vec(x0, y0);
		screen->box.size = Vec(std::max(0.f, x1 - x0), y1 - y0);
		screen->visible = screen->box.size.x > mm2px(8.f);
		handle->box.pos = Vec(box.size.x - handle->box.size.x, 0);
	}

	void step() override {
		Hydra* m = dynamic_cast<Hydra*>(module);
		if (m) {
			box.size.x = m->width * RACK_GRID_WIDTH;
		}
		layout();
		ModuleWidget::step();
	}

	void appendContextMenu(Menu* menu) override {
		Hydra* m = dynamic_cast<Hydra*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Visualizer"));
		menu->addChild(createMenuItem("Open in browser", m->url(), [=]() { system::openBrowser(m->url()); }));
		menu->addChild(createMenuItem("Copy address", "", [=]() { glfwSetClipboardString(APP->window->win, m->url().c_str()); }));
		menu->addChild(createSubmenuItem("Port", string::f("%d", m->bridge.port.load()), [=](Menu* menu) {
			for (int p = DEFAULT_PORT; p < DEFAULT_PORT + 8; p++) {
				menu->addChild(createCheckMenuItem(string::f("%d", p), "",
					[=]() { return m->preferredPort == p; },
					[=]() {
						m->preferredPort = p;
						m->startBridge();
					}));
			}
		}));
		menu->addChild(createIndexSubmenuItem("Panel preview", {"Off", "Small (128 px)", "Medium (256 px)", "Large (384 px)"},
			[=]() { return m->previewWidth <= 0 ? 0 : m->previewWidth <= 128 ? 1 : m->previewWidth <= 256 ? 2 : 3; },
			[=](size_t i) {
				static const int widths[] = {0, 128, 256, 384};
				m->previewWidth = widths[i];
				m->bridge.previewWidth = widths[i];
			}));
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Voltages"));
		menu->addChild(createBoolPtrMenuItem("Smooth outputs", "", &m->smoothOutputs));
		menu->addChild(createIndexSubmenuItem("Clock pulses per beat", {"1", "2", "4", "8", "24"},
			[=]() {
				switch (m->ppqn) { case 2: return 1; case 4: return 2; case 8: return 3; case 24: return 4; default: return 0; }
			},
			[=](size_t i) {
				static const int v[] = {1, 2, 4, 8, 24};
				m->ppqn = v[i];
			}));
		menu->addChild(createMenuLabel("Drag the right edge to resize"));
	}
};

Model* modelHydra = createModel<Hydra, HydraWidget>("Hydra");
