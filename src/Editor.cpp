// Hydra Editor: an expander that shows the running Hydra patch as editable
// text inside Rack. Ctrl+Enter (or RUN) sends it to the browser, where it runs
// and is saved in the patch, and into the active Scenes pad, the same as
// Ctrl+Shift+Enter in the browser. The browser's status line, errors included,
// is shown under the text.
//
// It links to a Hydra module beside it, or one module further along the row,
// so the order Hydra, Scenes, Editor works too.
#include "Hydra.hpp"
#include <algorithm>

namespace {
const int EDITOR_DEFAULT_HP = 24;
const float ED_TOP = 12.0f;        // text area
const float ED_BOTTOM = 109.0f;
const float ED_STATUS_Y = 114.0f;  // status line baseline
const float ED_BTN_Y = 117.0f, ED_BTN_H = 6.0f, ED_BTN_W = 14.0f;
}

struct HydraEditor : Module {
	int width = EDITOR_DEFAULT_HP;
	int panelTheme = THEME_DARK;

	HydraEditor() {
		config(0, 0, 0, 0);
	}

	/** Hydra next to this module, or one step further along (past Scenes). */
	Hydra* findHydra() {
		Module* left = leftExpander.module;
		Module* right = rightExpander.module;
		for (int step = 0; step < 2; step++) {
			if (left && left->model == modelHydra)
				return static_cast<Hydra*>(left);
			if (right && right->model == modelHydra)
				return static_cast<Hydra*>(right);
			left = left ? left->leftExpander.module : nullptr;
			right = right ? right->rightExpander.module : nullptr;
		}
		return nullptr;
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "width", json_integer(width));
		json_object_set_new(rootJ, "theme", json_integer(panelTheme));
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (json_t* w = json_object_get(rootJ, "width"))
			width = clamp((int) json_integer_value(w), 12, 64);
		if (json_t* t = json_object_get(rootJ, "theme"))
			panelTheme = clamp((int) json_integer_value(t), 0, 2);
	}
};

static const Palette& editorPalette(HydraEditor* m) {
	return palette(themeIsLight(m ? m->panelTheme : THEME_DARK));
}

struct EditorWidget;

struct CodeField : app::LedDisplayTextField {
	EditorWidget* ew = nullptr;
	float scroll = 0.f;      // px scrolled down
	float lineH = 14.f;      // measured from the font
	int lastCursor = -1;

	void onSelectKey(const SelectKeyEvent& e) override;

	int lineCount() {
		return 1 + (int) std::count(text.begin(), text.end(), '\n');
	}
	float maxScroll() {
		return std::max(0.f, lineCount() * lineH - (box.size.y - 10.f));
	}
	void onHoverScroll(const HoverScrollEvent& e) override {
		scroll = clamp(scroll - e.scrollDelta.y, 0.f, maxScroll());
		e.consume(this);
	}
	void step() override {
		// measure the line height the way the text is drawn
		std::shared_ptr<window::Font> f = APP->window->loadFont(fontPath);
		if (f && f->handle >= 0) {
			NVGcontext* vg = APP->window->vg;
			nvgSave(vg);
			nvgFontFaceId(vg, f->handle);
			nvgFontSize(vg, 12);
			float lh = 0.f;
			nvgTextMetrics(vg, nullptr, nullptr, &lh);
			nvgRestore(vg);
			if (lh > 1.f)
				lineH = lh;
		}
		// keep the cursor in view as you type or move
		if (cursor != lastCursor) {
			lastCursor = cursor;
			int line = (int) std::count(text.begin(), text.begin() + clamp(cursor, 0, (int) text.size()), '\n');
			float y = line * lineH;
			float viewH = box.size.y - 10.f;
			if (y - scroll < 0.f)
				scroll = y;
			else if (y + lineH - scroll > viewH)
				scroll = y + lineH - viewH;
		}
		scroll = clamp(scroll, 0.f, maxScroll());
		textOffset.y = 5.f - scroll;
		app::LedDisplayTextField::step();
	}
};

struct EditorButton : OpaqueWidget {
	HydraEditor* module = nullptr;
	std::string label;
	std::function<void()> action;
	bool hovered = false;
	void onEnter(const EnterEvent& e) override { hovered = true; }
	void onLeave(const LeaveEvent& e) override { hovered = false; }
	void onButton(const ButtonEvent& e) override {
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
			if (action)
				action();
			e.consume(this);
		}
		OpaqueWidget::onButton(e);
	}
	void draw(const DrawArgs& args) override {
		const Palette& P = editorPalette(module);
		NVGcontext* vg = args.vg;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, mm2px(1.35f));
		nvgFillColor(vg, hovered ? P.plateHover : P.plate);
		nvgFill(vg);
		nvgStrokeColor(vg, hovered ? ACCENT : P.rule);
		nvgStrokeWidth(vg, mm2px(0.169f));
		nvgStroke(vg);
		auto semi = font("Figtree-SemiBold.ttf");
		if (semi) {
			nvgFontFaceId(vg, semi->handle);
			nvgFontSize(vg, mm2px(TYPE_NOTE * NVG_EM));
			nvgFillColor(vg, P.ink);
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgText(vg, box.size.x / 2, box.size.y / 2, label.c_str(), nullptr);
		}
	}
};

struct EditorPanel : Widget {
	HydraEditor* module = nullptr;
	EditorWidget* ew = nullptr;
	void draw(const DrawArgs& args) override;
};

struct EditorWidget : ModuleWidget {
	EditorPanel* panel;
	CodeField* field;
	EditorButton* runBtn;
	EditorButton* revertBtn;
	widget::SvgWidget* logo;
	int shownLight = -1;
	uint32_t seenCode = (uint32_t) -1;
	std::string loadedCode;   // what the field last took from Hydra
	Hydra* linked = nullptr;

	EditorWidget(HydraEditor* module) {
		setModule(module);
		box.size = Vec(EDITOR_DEFAULT_HP * RACK_GRID_WIDTH, RACK_GRID_HEIGHT);

		panel = new EditorPanel;
		panel->module = module;
		panel->ew = this;
		addChild(panel);

		field = createWidget<CodeField>(mm2px(Vec(HP * 0.6f, ED_TOP)));
		field->ew = this;
		field->multiline = true;
		field->color = INK;
		field->bgColor = SCREEN;
		field->placeholder = "Place beside Hydra (or beside Scenes next to Hydra).\nThe running patch shows here; Ctrl+Enter runs your edit.";
		addChild(field);

		runBtn = new EditorButton;
		runBtn->module = module;
		runBtn->label = "RUN";
		runBtn->action = [=]() { run(); };
		addChild(runBtn);

		revertBtn = new EditorButton;
		revertBtn->module = module;
		revertBtn->label = "REVERT";
		revertBtn->action = [=]() { revert(); };
		addChild(revertBtn);

		logo = new widget::SvgWidget;
		logo->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Editor-logo.svg")));
		addChild(logo);
		layout();
	}

	void layout() {
		HydraEditor* m = dynamic_cast<HydraEditor*>(module);
		int hp = m ? m->width : EDITOR_DEFAULT_HP;
		box.size.x = hp * RACK_GRID_WIDTH;
		panel->box.size = box.size;
		float inset = mm2px(HP * 0.6f);
		field->box.pos = Vec(inset, mm2px(ED_TOP));
		field->box.size = Vec(box.size.x - 2 * inset, mm2px(ED_BOTTOM - ED_TOP));
		runBtn->box.size = mm2px(Vec(ED_BTN_W, ED_BTN_H));
		runBtn->box.pos = Vec(inset, mm2px(ED_BTN_Y));
		revertBtn->box.size = mm2px(Vec(ED_BTN_W + 4.f, ED_BTN_H));
		revertBtn->box.pos = Vec(inset + mm2px(ED_BTN_W + 2.f), mm2px(ED_BTN_Y));
		// logo: bottom right, beside the buttons
		logo->box.pos = Vec(box.size.x - inset - logo->box.size.x, mm2px(ED_BTN_Y + ED_BTN_H / 2) - logo->box.size.y / 2);
	}

	void run() {
		HydraEditor* m = dynamic_cast<HydraEditor*>(module);
		Hydra* h = m ? m->findHydra() : nullptr;
		if (!h)
			return;
		std::string code = field->getText();
		h->bridge.submitCode(code);
		loadedCode = code;
		seenCode = h->bridge.codeChangeSerial();
	}

	void revert() {
		HydraEditor* m = dynamic_cast<HydraEditor*>(module);
		Hydra* h = m ? m->findHydra() : nullptr;
		if (!h)
			return;
		loadedCode = h->bridge.getCode();
		field->setText(loadedCode);
		seenCode = h->bridge.codeChangeSerial();
	}

	bool edited() { return field->getText() != loadedCode; }

	void step() override {
		HydraEditor* m = dynamic_cast<HydraEditor*>(module);
		if (m) {
			int l = themeIsLight(m->panelTheme);
			if (l != shownLight) {
				shownLight = l;
				logo->setSvg(Svg::load(asset::plugin(pluginInstance, l ? "res/Editor-logo-light.svg" : "res/Editor-logo.svg")));
			}
			Hydra* h = m->findHydra();
			if (h != linked) {
				linked = h;
				seenCode = (uint32_t) -1;
			}
			// take new code from Hydra (a pad press, a browser edit, Randomize)
			// unless you are in the middle of typing an edit here
			if (h) {
				uint32_t s = h->bridge.codeChangeSerial();
				bool typing = APP->event->getSelectedWidget() == field && edited();
				if (s != seenCode && !typing) {
					seenCode = s;
					loadedCode = h->bridge.getCode();
					if (field->getText() != loadedCode)
						field->setText(loadedCode);
				}
			}
			if (box.size.x != m->width * RACK_GRID_WIDTH)
				layout();
		}
		ModuleWidget::step();
	}

	void appendContextMenu(Menu* menu) override {
		HydraEditor* m = dynamic_cast<HydraEditor*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Editor"));
		menu->addChild(createMenuItem("Run", "Ctrl+Enter", [=]() { run(); }, !m->findHydra()));
		menu->addChild(createMenuItem("Revert to the running patch", "", [=]() { revert(); }, !m->findHydra()));
		menu->addChild(createIndexSubmenuItem("Width", {"16 HP", "24 HP", "32 HP", "40 HP", "48 HP"},
			[=]() {
				switch (m->width) { case 16: return 0; case 32: return 2; case 40: return 3; case 48: return 4; default: return 1; }
			},
			[=](size_t i) {
				static const int w[] = {16, 24, 32, 40, 48};
				m->width = w[i];
			}));
		menu->addChild(createIndexPtrSubmenuItem("Panel theme", THEME_NAMES, &m->panelTheme));
		menu->addChild(createMenuLabel("Shift+Enter also runs; Tab indents"));
	}
};

void CodeField::onSelectKey(const SelectKeyEvent& e) {
	if (e.action == GLFW_PRESS || e.action == GLFW_REPEAT) {
		int mods = e.mods & RACK_MOD_MASK;
		if ((e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER) && (mods == RACK_MOD_CTRL || mods == GLFW_MOD_SHIFT || mods == (RACK_MOD_CTRL | GLFW_MOD_SHIFT))) {
			if (e.action == GLFW_PRESS && ew)
				ew->run();
			e.consume(this);
			return;
		}
		if (e.key == GLFW_KEY_TAB && mods == 0) {
			insertText("  ");
			e.consume(this);
			return;
		}
	}
	app::LedDisplayTextField::onSelectKey(e);
}

void EditorPanel::draw(const DrawArgs& args) {
	const Palette& P = editorPalette(module);
	NVGcontext* vg = args.vg;
	nvgBeginPath(vg);
	nvgRect(vg, 0, 0, box.size.x, box.size.y);
	nvgFillColor(vg, P.face);
	nvgFill(vg);
	nvgBeginPath(vg);
	nvgRect(vg, 0.5f, 0.5f, box.size.x - 1.f, box.size.y - 1.f);
	nvgStrokeColor(vg, P.faceEdge);
	nvgStrokeWidth(vg, 1.f);
	nvgStroke(vg);

	float wMm = box.size.x / mm2px(1.f);
	// the code screen behind the text field
	nvgBeginPath(vg);
	nvgRoundedRect(vg, mm2px(HP * 0.6f), mm2px(ED_TOP), box.size.x - 2 * mm2px(HP * 0.6f), mm2px(ED_BOTTOM - ED_TOP), mm2px(1.27f));
	nvgFillColor(vg, SCREEN);
	nvgFill(vg);
	auto bold = font("Figtree-ExtraBold.ttf");
	auto reg = font("Figtree-Regular.ttf");
	text(vg, bold, TYPE_TITLE, P.ink, NVG_ALIGN_LEFT, HP, TITLE_BASELINE, "EDITOR");
	text(vg, reg, TYPE_NOTE, P.inkSoft, NVG_ALIGN_RIGHT, wMm - HP, TITLE_BASELINE, "Ctrl+Enter runs");

	// status: link state, edits waiting, or the browser's last line
	std::string msg;
	NVGcolor c = P.inkSoft;
	Hydra* h = module ? module->findHydra() : nullptr;
	if (!module)
		msg = "edit Hydra code inside Rack";
	else if (!h)
		msg = "place beside Hydra or Scenes";
	else if (h->bridge.clients.load() == 0)
		msg = "press OPEN on Hydra to start the visualizer";
	else {
		std::string log;
		bool err = false;
		uint32_t serial = 0;
		h->bridge.getLog(log, err, serial);
		if (ew && ew->edited())
			msg = "edited, Ctrl+Enter or RUN to run it";
		else
			msg = log;
		if (err && !(ew && ew->edited())) {
			c = nvgRGB(0xFF, 0x6B, 0x6B);
			msg = log;
		}
	}
	// keep it on one line
	if (msg.size() > 90)
		msg = msg.substr(0, 87) + "...";
	for (char& ch : msg)
		if (ch == '\n')
			ch = ' ';
	text(vg, reg, TYPE_NOTE, c, NVG_ALIGN_LEFT, HP * 0.6f, ED_STATUS_Y, msg);
	Widget::draw(args);
}

Model* modelEditor = createModel<HydraEditor, EditorWidget>("HydraEditor");
