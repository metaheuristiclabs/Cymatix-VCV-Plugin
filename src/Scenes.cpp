// Scenes: an expander for Cymatix. Sixteen pads, each holding one Cymatix patch.
//
// Place it right next to a Cymatix module, on either side. Pressing a pad loads
// its patch into Cymatix. While a scene is active, code you run in the browser
// (Ctrl+Shift+Enter) is saved back into that scene. Pressing an empty pad
// copies the code Cymatix is running into it, so you can branch a variation.
// Everything is saved in the Rack patch.
#include "Cymatix.hpp"
#include "RandomPatch.hpp"

namespace {

const int NUM_SCENES = 16;
const int SCENES_HP = 10;
const float SCENES_W = SCENES_HP * HP;
const float PAD = 8.0f;                                  // pad size, mm
const float PAD_X[4] = {10.16f, 20.32f, 30.48f, 40.64f}; // 2 HP apart
const float PAD_Y[4] = {19.0f, 29.16f, 39.32f, 49.48f};
const float NAME_Y0 = 56.5f, NAME_H = 7.5f;              // scene name screen
const float IN_X[3] = {10.16f, 25.4f, 40.64f};
const float IN_Y = 75.0f;
const float OUT_X[2] = {17.78f, 33.02f};
const float SC_OUT_Y = 101.0f;
const float VOLTS_PER_SCENE = 10.f / NUM_SCENES;         // 0.625 V

// "// Metaheuristic Labs · Cymatix: Attractor Lattice" -> "Attractor Lattice"
std::string sceneName(const std::string& code, size_t maxLen = 26) {
	std::string line;
	size_t start = code.find_first_not_of(" \t\r\n");
	if (start == std::string::npos)
		return "";
	size_t end = code.find('\n', start);
	line = code.substr(start, end == std::string::npos ? std::string::npos : end - start);
	if (line.compare(0, 2, "//") != 0)
		return "untitled";
	line = line.substr(2);
	size_t colon = line.rfind(':');
	if (colon != std::string::npos)
		line = line.substr(colon + 1);
	size_t a = line.find_first_not_of(" \t\r");
	size_t b = line.find_last_not_of(" \t\r");
	if (a == std::string::npos)
		return "untitled";
	line = line.substr(a, b - a + 1);
	if (line.size() > maxLen)
		line = line.substr(0, maxLen - 1) + "…";
	return line;
}

// The same code with its name, the first comment line, set to `name`.
std::string withName(const std::string& code, std::string name) {
	for (char& c : name)
		if (c == '\n' || c == '\r')
			c = ' ';
	size_t start = code.find_first_not_of(" \t\r\n");
	if (start == std::string::npos)
		return "// Metaheuristic Labs · Cymatix: " + name + "\n";
	size_t end = code.find('\n', start);
	std::string line = code.substr(start, end == std::string::npos ? std::string::npos : end - start);
	std::string rest = end == std::string::npos ? "" : code.substr(end);
	if (line.compare(0, 2, "//") == 0) {
		size_t colon = line.rfind(':');
		std::string head = colon != std::string::npos ? line.substr(0, colon + 1) : std::string("// Metaheuristic Labs · Cymatix:");
		return code.substr(0, start) + head + " " + name + rest;
	}
	return "// Metaheuristic Labs · Cymatix: " + name + "\n" + code;
}

std::string readFile(const std::string& path) {
	FILE* f = std::fopen(path.c_str(), "rb");
	if (!f)
		return "";
	std::string s;
	char buf[4096];
	size_t n;
	while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
		s.append(buf, n);
	std::fclose(f);
	return s;
}

} // namespace

struct Scenes : Module {
	enum ParamId {
		ENUMS(PAD_PARAMS, NUM_SCENES),
		PARAMS_LEN
	};
	enum InputId {
		NEXT_INPUT,
		RESET_INPUT,
		SELECT_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		CHANGE_OUTPUT,
		SCENE_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	// Only the UI thread touches the scene code.
	std::string scenes[NUM_SCENES];
	std::atomic<int> active{-1};     // scene loaded into Cymatix, -1 for none
	std::atomic<int> requested{-1};  // set by the audio thread, applied by the UI thread
	uint32_t lastCodeEdit = 0;
	bool editSeen = false;
	Cymatix* linkedHydra = nullptr;    // UI thread only

	dsp::SchmittTrigger padTrig[NUM_SCENES];
	dsp::SchmittTrigger nextTrig, resetTrig;
	dsp::PulseGenerator changePulse;
	int lastSelect = -1;
	int lastActiveSeen = -1;
	int panelTheme = THEME_DARK;
	std::atomic<uint32_t> storedMask{0};  // which pads hold code, for the audio thread

	Scenes() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int i = 0; i < NUM_SCENES; i++)
			configButton(PAD_PARAMS + i, string::f("Scene %d", i + 1));
		configInput(NEXT_INPUT, "Next scene (trigger)");
		configInput(RESET_INPUT, "Reset to scene 1 (trigger)");
		configInput(SELECT_INPUT, "Scene select (0 to 10 V, 0.625 V per scene)");
		configOutput(CHANGE_OUTPUT, "Trigger on scene change");
		configOutput(SCENE_OUTPUT, "Active scene (0.625 V per scene)");
		seed();
	}

	void seed() {
		static const char* files[NUM_SCENES] = {
			"01-attractor-lattice.js", "02-elliptic-feedback.js", "03-four-curves.js",
			"04-cassini-feedback.js", "05-torus-chart.js", "06-spiral-lens.js", "07-devils-curve.js",
			"08-hypercone.js", "09-klein-loop.js", "10-moshed-rings.js", "11-moshed-folium.js",
			"12-beat-mosh.js", "13-modular-arithmetic.js", "14-level-set-algebra.js",
			"15-lissajous-chart.js", "16-moshed-torus.js",
		};
		for (int i = 0; i < NUM_SCENES; i++)
			scenes[i].clear();
		for (int i = 0; i < NUM_SCENES; i++)
			scenes[i] = readFile(asset::plugin(pluginInstance, std::string("res/scenes/") + files[i]));
		active = -1;
		updateMask();
	}

	void updateMask() {
		uint32_t m = 0;
		for (int i = 0; i < NUM_SCENES; i++)
			if (!scenes[i].empty())
				m |= 1u << i;
		storedMask = m;
	}

	void onReset(const ResetEvent& e) override {
		Module::onReset(e);
		seed();
	}

	int nextStored(int from) {
		uint32_t m = storedMask.load();
		if (!m)
			return -1;
		for (int k = 1; k <= NUM_SCENES; k++) {
			int i = ((from < 0 ? -1 : from) + k) % NUM_SCENES;
			if (m & (1u << i))
				return i;
		}
		return -1;
	}

	void process(const ProcessArgs& args) override {
		int cur = requested.load() >= 0 ? requested.load() : active.load();
		int want = -1;
		for (int i = 0; i < NUM_SCENES; i++)
			if (padTrig[i].process(params[PAD_PARAMS + i].getValue()))
				want = i;
		if (nextTrig.process(inputs[NEXT_INPUT].getVoltage(), 0.1f, 1.f))
			want = nextStored(cur);
		if (resetTrig.process(inputs[RESET_INPUT].getVoltage(), 0.1f, 1.f))
			want = nextStored(-1);
		if (inputs[SELECT_INPUT].isConnected()) {
			int sel = clamp((int) std::floor(inputs[SELECT_INPUT].getVoltage() / VOLTS_PER_SCENE + 1e-4f), 0, NUM_SCENES - 1);
			// act on a change of voltage only, and skip empty pads
			if (sel != lastSelect) {
				lastSelect = sel;
				if (storedMask.load() & (1u << sel))
					want = sel;
			}
		}
		else {
			lastSelect = -1;
		}
		if (want >= 0 && want != cur)
			requested = want;
		else if (want >= 0 && want == cur && requested.load() < 0)
			requested = want;  // pressing the active pad loads it again

		int a = active.load();
		if (a != lastActiveSeen) {
			if (lastActiveSeen != -1 || a != -1)
				changePulse.trigger(1e-3f);
			lastActiveSeen = a;
		}
		outputs[CHANGE_OUTPUT].setVoltage(changePulse.process(args.sampleTime) ? 10.f : 0.f);
		outputs[SCENE_OUTPUT].setVoltage(a >= 0 ? a * VOLTS_PER_SCENE : 0.f);
	}

	// ---- UI thread

	/** Cymatix beside this module, or one module further along (past the Editor). */
	Cymatix* findCymatix() {
		Module* left = leftExpander.module;
		Module* right = rightExpander.module;
		for (int step = 0; step < 2; step++) {
			if (left && left->model == modelCymatix)
				return static_cast<Cymatix*>(left);
			if (right && right->model == modelCymatix)
				return static_cast<Cymatix*>(right);
			left = left ? left->leftExpander.module : nullptr;
			right = right ? right->rightExpander.module : nullptr;
		}
		return nullptr;
	}

	/** Called every frame from the widget. Applies requests and saves edits. */
	void uiStep() {
		Cymatix* h = findCymatix();
		if (h != linkedHydra) {
			linkedHydra = h;
			editSeen = false;
		}
		if (!h)
			return;
		uint32_t edits = h->bridge.codeEditSerial();
		if (!editSeen) {
			lastCodeEdit = edits;  // don't save edits made before we were linked
			editSeen = true;
		}
		int req = requested.exchange(-1);
		if (req >= 0 && req < NUM_SCENES) {
			if (scenes[req].empty()) {
				// an empty pad takes a copy of what is running now
				scenes[req] = h->bridge.getCode();
				updateMask();
			}
			else {
				h->bridge.setCode(scenes[req]);
			}
			active = req;
		}
		if (edits != lastCodeEdit) {
			lastCodeEdit = edits;
			int a = active.load();
			if (a >= 0) {
				scenes[a] = h->bridge.getCode();
				updateMask();
			}
		}
	}

	/** Puts a new random patch in Cymatix. No pad changes: the active pad is let go,
	so later edits aren't saved over it. Save it to a pad from the pad's menu. */
	void randomize() {
		Cymatix* h = findCymatix();
		if (!h)
			return;
		h->bridge.setCode(randompatch::make(std::random_device{}()));
		active = -1;
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_t* arr = json_array();
		for (int i = 0; i < NUM_SCENES; i++)
			json_array_append_new(arr, json_stringn(scenes[i].data(), scenes[i].size()));
		json_object_set_new(rootJ, "scenes", arr);
		json_object_set_new(rootJ, "active", json_integer(active.load()));
		json_object_set_new(rootJ, "theme", json_integer(panelTheme));
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		json_t* arr = json_object_get(rootJ, "scenes");
		if (json_is_array(arr)) {
			for (int i = 0; i < NUM_SCENES; i++) {
				json_t* s = json_array_get(arr, i);
				scenes[i] = json_is_string(s) ? std::string(json_string_value(s), json_string_length(s)) : "";
			}
		}
		if (json_t* a = json_object_get(rootJ, "active"))
			active = clamp((int) json_integer_value(a), -1, NUM_SCENES - 1);
		if (json_t* t = json_object_get(rootJ, "theme"))
			panelTheme = clamp((int) json_integer_value(t), 0, 2);
		lastActiveSeen = active.load();  // loading a patch is not a scene change
		updateMask();
	}
};

// ------------------------------------------------------------------ widgets

// Undo for saving over or clearing a pad.
struct PadChange : history::ModuleAction {
	int index = 0;
	std::string before, after;
	void apply(const std::string& code) {
		if (Scenes* m = dynamic_cast<Scenes*>(APP->engine->getModule(moduleId))) {
			m->scenes[index] = code;
			m->updateMask();
		}
	}
	void undo() override { apply(before); }
	void redo() override { apply(after); }
};

static void setPad(Scenes* m, int index, const std::string& code, const char* what) {
	PadChange* h = new PadChange;
	h->name = string::f("%s scene %d", what, index + 1);
	h->moduleId = m->id;
	h->index = index;
	h->before = m->scenes[index];
	h->after = code;
	h->redo();
	APP->history->push(h);
}

// "Rename" field in a pad's menu: Enter saves the new name.
struct PadNameField : ui::TextField {
	Scenes* m = nullptr;
	int index = 0;
	void onSelectKey(const SelectKeyEvent& e) override {
		if (e.action == GLFW_PRESS && (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER)) {
			std::string name = getText();
			if (m && !name.empty() && !m->scenes[index].empty()) {
				std::string code = withName(m->scenes[index], name);
				setPad(m, index, code, "rename");
				// keep the running copy in step, so a later edit keeps the new name
				Cymatix* h = m->findCymatix();
				if (h && m->active.load() == index)
					h->bridge.setCode(code);
			}
			if (ui::MenuOverlay* overlay = getAncestorOfType<ui::MenuOverlay>())
				overlay->requestDelete();
			e.consume(this);
			return;
		}
		ui::TextField::onSelectKey(e);
	}
};

struct ScenePad : app::Switch {
	Scenes* sm = nullptr;
	int index = 0;

	ScenePad() {
		momentary = true;
		box.size = mm2px(Vec(PAD, PAD));
	}

	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		bool stored = sm ? !sm->scenes[index].empty() : index < 3;
		float r = mm2px(1.2f);
		nvgBeginPath(vg);
		const Palette& P = palette(themeIsLight(sm ? sm->panelTheme : THEME_DARK));
		nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, r);
		nvgFillColor(vg, P.plate);
		nvgFill(vg);
		nvgStrokeColor(vg, stored ? P.padStored : P.rule);
		nvgStrokeWidth(vg, mm2px(stored ? 0.3f : 0.169f));
		nvgStroke(vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1) {
			NVGcontext* vg = args.vg;
			bool isActive = sm && sm->active.load() == index;
			bool stored = sm ? !sm->scenes[index].empty() : index < 3;
			if (isActive) {
				float inset = mm2px(0.9f);
				nvgBeginPath(vg);
				nvgRoundedRect(vg, inset, inset, box.size.x - 2 * inset, box.size.y - 2 * inset, mm2px(0.8f));
				nvgFillColor(vg, ACCENT);
				nvgFill(vg);
				NVGpaint glow = nvgBoxGradient(vg, 0, 0, box.size.x, box.size.y, mm2px(1.2f), mm2px(2.5f),
					nvgTransRGBA(ACCENT, 70), nvgTransRGBA(ACCENT, 0));
				nvgBeginPath(vg);
				nvgRect(vg, -mm2px(2.f), -mm2px(2.f), box.size.x + mm2px(4.f), box.size.y + mm2px(4.f));
				nvgFillPaint(vg, glow);
				nvgFill(vg);
			}
			auto semi = font("Figtree-SemiBold.ttf");
			if (semi) {
				nvgFontFaceId(vg, semi->handle);
				nvgFontSize(vg, mm2px(TYPE_NOTE * NVG_EM));
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
				const Palette& P = palette(themeIsLight(sm ? sm->panelTheme : THEME_DARK));
				nvgFillColor(vg, isActive ? nvgRGB(0x0B, 0x0B, 0x0D) : stored ? P.ink : P.padEmptyInk);
				nvgText(vg, box.size.x / 2, box.size.y / 2 + mm2px(0.1f), std::to_string(index + 1).c_str(), nullptr);
			}
		}
		app::Switch::drawLayer(args, layer);
	}

	void appendContextMenu(Menu* menu) override {
		if (!sm)
			return;
		Scenes* m = sm;
		int i = index;
		bool linked = m->linkedHydra != nullptr;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Save the running patch here", m->scenes[i].empty() ? "" : "replaces it", [=]() {
			if (Cymatix* h = m->findCymatix()) {
				setPad(m, i, h->bridge.getCode(), "save over");
				m->active = i;
			}
		}, !linked));
		if (!m->scenes[i].empty()) {
			menu->addChild(createMenuLabel("Name (type, then Enter)"));
			PadNameField* nameField = new PadNameField;
			nameField->m = m;
			nameField->index = i;
			nameField->box.size.x = 180;
			std::string current = sceneName(m->scenes[i], 1000);
			if (current == "untitled")
				current = "";
			nameField->setText(current);
			nameField->selectAll();
			menu->addChild(nameField);
		}
		menu->addChild(createMenuItem("Randomize into this pad", m->scenes[i].empty() ? "" : "replaces it", [=]() {
			if (Cymatix* h = m->findCymatix()) {
				std::string code = randompatch::make(std::random_device{}());
				setPad(m, i, code, "randomize");
				h->bridge.setCode(code);
				m->active = i;
			}
		}, !linked));
		menu->addChild(createMenuItem("Copy", "", [=]() {
			glfwSetClipboardString(APP->window->win, m->scenes[i].c_str());
		}, m->scenes[i].empty()));
		const char* clip = glfwGetClipboardString(APP->window->win);
		bool canPaste = clip && clip[0];
		menu->addChild(createMenuItem("Paste", m->scenes[i].empty() ? "" : "replaces it", [=]() {
			const char* c = glfwGetClipboardString(APP->window->win);
			if (c && c[0])
				setPad(m, i, c, "paste into");
		}, !canPaste));
		menu->addChild(createMenuItem("Clear this pad", "", [=]() {
			setPad(m, i, "", "clear");
			if (m->active.load() == i)
				m->active = -1;
		}, m->scenes[i].empty()));
		menu->addChild(createMenuLabel("Edit > Undo takes back a save, randomize, paste, rename or clear"));
	}
};

struct ScenesPanel : Widget {
	Scenes* module = nullptr;
	widget::SvgWidget* art;

	int shownLight = -1;

	ScenesPanel() {
		art = new widget::SvgWidget;
		art->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Scenes.svg")));
		addChild(art);
		box.size = art->box.size;
	}

	bool light() { return themeIsLight(module ? module->panelTheme : THEME_DARK); }

	void step() override {
		int l = light();
		if (l != shownLight) {
			shownLight = l;
			art->setSvg(Svg::load(asset::plugin(pluginInstance, palette(l).scenesSvg)));
		}
		Widget::step();
	}

	void draw(const DrawArgs& args) override {
		Widget::draw(args);
		NVGcontext* vg = args.vg;
		const Palette& P = palette(light());
		nvgBeginPath(vg);
		nvgRect(vg, 0.5f, 0.5f, box.size.x - 1.f, box.size.y - 1.f);
		nvgStrokeColor(vg, P.faceEdge);
		nvgStrokeWidth(vg, 1.f);
		nvgStroke(vg);
		auto bold = font("Figtree-ExtraBold.ttf");
		auto reg = font("Figtree-Regular.ttf");
		text(vg, bold, TYPE_TITLE, P.ink, NVG_ALIGN_LEFT, HP, TITLE_BASELINE, "SCENES");
		const char* inLabels[3] = {"NEXT", "RST", "SEL"};
		for (int i = 0; i < 3; i++)
			text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, IN_X[i], IN_Y + GAP_JACK, inLabels[i]);
		text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, OUT_X[0], SC_OUT_Y + GAP_JACK, "CHG");
		text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, OUT_X[1], SC_OUT_Y + GAP_JACK, "SCN");
		text(vg, reg, TYPE_NOTE, P.inkSoft, NVG_ALIGN_RIGHT, SCENES_W - HP, TITLE_BASELINE, "beside Cymatix");
	}
};

// Shows the active scene's name, or how to link.
struct SceneName : Widget {
	Scenes* module = nullptr;

	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, mm2px(1.27f));
		nvgFillColor(vg, SCREEN);
		nvgFill(vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1) {
			NVGcontext* vg = args.vg;
			std::string line;
			NVGcolor c = INK;
			if (!module) {
				line = "1  Attractor Lattice";
			}
			else if (!module->linkedHydra) {
				line = "place next to Cymatix";
				c = INK_SOFT;
			}
			else {
				int a = module->active.load();
				if (a < 0) {
					line = "press a pad";
					c = INK_SOFT;
				}
				else {
					line = string::f("%d  ", a + 1) + sceneName(module->scenes[a]);
				}
			}
			auto reg = font("Figtree-Regular.ttf");
			if (reg) {
				nvgFontFaceId(vg, reg->handle);
				nvgFontSize(vg, mm2px(2.1f * NVG_EM));
				nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
				nvgFillColor(vg, c);
				nvgScissor(vg, mm2px(1.2f), 0, box.size.x - mm2px(2.4f), box.size.y);
				nvgText(vg, mm2px(1.8f), box.size.y / 2, line.c_str(), nullptr);
				nvgResetScissor(vg);
			}
			// link dot
			bool linked = module && module->linkedHydra;
			nvgBeginPath(vg);
			nvgCircle(vg, box.size.x - mm2px(2.0f), box.size.y / 2, mm2px(0.7f));
			nvgFillColor(vg, linked ? ACCENT : ACCENT_LO);
			nvgFill(vg);
		}
		Widget::drawLayer(args, layer);
	}
};

struct ScenesWidget : ModuleWidget {
	ScenesWidget(Scenes* module) {
		setModule(module);
		ScenesPanel* panel = new ScenesPanel;
		panel->module = module;
		addChild(panel);
		box.size = Vec(RACK_GRID_WIDTH * SCENES_HP, RACK_GRID_HEIGHT);

		for (int r = 0; r < 4; r++) {
			for (int c = 0; c < 4; c++) {
				int i = r * 4 + c;
				ScenePad* pad = createParamCentered<ScenePad>(mm2px(Vec(PAD_X[c], PAD_Y[r])), module, Scenes::PAD_PARAMS + i);
				pad->sm = module;
				pad->index = i;
				addParam(pad);
			}
		}
		SceneName* name = new SceneName;
		name->module = module;
		name->box.pos = mm2px(Vec(HP, NAME_Y0));
		name->box.size = mm2px(Vec(SCENES_W - 2 * HP, NAME_H));
		addChild(name);

		for (int i = 0; i < 3; i++)
			addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(IN_X[i], IN_Y)), module, Scenes::NEXT_INPUT + i));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(OUT_X[0], SC_OUT_Y)), module, Scenes::CHANGE_OUTPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(OUT_X[1], SC_OUT_Y)), module, Scenes::SCENE_OUTPUT));
	}

	void step() override {
		if (Scenes* m = dynamic_cast<Scenes*>(module))
			m->uiStep();
		ModuleWidget::step();
	}

	void appendContextMenu(Menu* menu) override {
		Scenes* m = dynamic_cast<Scenes*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Scenes"));
		int a = m->active.load();
		menu->addChild(createMenuItem("Clear the active scene", a >= 0 ? string::f("%d", a + 1) : "", [=]() {
			int i = m->active.load();
			if (i >= 0) {
				m->scenes[i].clear();
				m->active = -1;
				m->updateMask();
			}
		}, a < 0));
		menu->addChild(createMenuItem("Clear all scenes", "", [=]() {
			for (int i = 0; i < NUM_SCENES; i++)
				m->scenes[i].clear();
			m->active = -1;
			m->updateMask();
		}));
		menu->addChild(createMenuItem("Randomize the running patch", "", [=]() { m->randomize(); }, !m->linkedHydra));
		menu->addChild(createMenuItem("Restore the example scenes", "", [=]() { m->seed(); }));
		menu->addChild(createIndexPtrSubmenuItem("Panel theme", THEME_NAMES, &m->panelTheme));
		menu->addChild(createMenuLabel("Press an empty pad to copy the running patch into it"));
		menu->addChild(createMenuLabel("Right-click a pad to save the running patch over it"));
	}
};

Model* modelScenes = createModel<Scenes, ScenesWidget>("CymatixScenes");
