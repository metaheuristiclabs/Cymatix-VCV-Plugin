// Cymatix Editor: an expander that shows the running Cymatix patch as editable
// text inside Rack. Ctrl+Enter (or RUN) sends it to the browser, where it runs
// and is saved in the patch, and into the active Scenes pad, the same as
// Ctrl+Shift+Enter in the browser. The browser's status line, errors included,
// is shown under the text.
//
// It links to a Cymatix module beside it, or one module further along the row,
// so the order Cymatix, Scenes, Editor works too.
#include "Cymatix.hpp"
#include <algorithm>
#include <cmath>

namespace {
const int EDITOR_DEFAULT_HP = 24;
const float ED_TOP = 12.0f;        // text area
const float ED_BOTTOM = 109.0f;
const float ED_STATUS_Y = 114.0f;  // status line baseline
const float ED_BTN_Y = 117.0f, ED_BTN_H = 6.0f, ED_BTN_W = 14.0f;
const float ED_LOGO_X = 0.75f;     // logo centre, as a fraction of the panel width
}

struct CymatixEditor : Module {
	int width = EDITOR_DEFAULT_HP;
	int panelTheme = THEME_DARK;

	CymatixEditor() {
		config(0, 0, 0, 0);
	}

	/** Cymatix next to this module, or one step further along (past Scenes). */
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

static const Palette& editorPalette(CymatixEditor* m) {
	return palette(themeIsLight(m ? m->panelTheme : THEME_DARK));
}

struct EditorWidget;

// The code text field. Rack's own text field draws all the text and only
// lays out its first 32 rows for the caret and clicks, so this one does its
// own layout: wrapped rows, a scroll offset, a scrollbar you can drag, the
// mouse wheel, and the view following the cursor. Editing, selection and the
// clipboard still come from Rack's TextField.
struct CodeField : app::LedDisplayTextField {
	EditorWidget* ew = nullptr;

	struct Row { int start, end, next; };
	std::vector<Row> rows;
	std::string laidText;
	float laidWidth = -1.f;
	float lineH = 14.f;
	float scroll = 0.f;          // px scrolled down
	int lastCursor = -1;
	std::string lastText;
	bool draggingBar = false;
	float barGrab = 0.f;         // where on the thumb the drag started

	static constexpr float PAD = 5.f;
	static constexpr float BAR_W = 7.f;
	static constexpr float FONT = 12.f;

	float viewH() { return box.size.y - 2 * PAD; }
	float contentH() { return std::max(1, (int) rows.size()) * lineH; }
	float maxScroll() { return std::max(0.f, contentH() - viewH()); }
	float textW() { return box.size.x - 2 * PAD - BAR_W; }

	bool setFont(NVGcontext* vg) {
		std::shared_ptr<window::Font> f = APP->window->loadFont(fontPath);
		if (!f || f->handle < 0)
			return false;
		nvgFontFaceId(vg, f->handle);
		nvgFontSize(vg, FONT);
		nvgTextLetterSpacing(vg, 0.f);
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		return true;
	}

	/** Wraps the text into rows at the current width. */
	void relayout(NVGcontext* vg) {
		if (text == laidText && box.size.x == laidWidth && !rows.empty())
			return;
		nvgSave(vg);
		nvgResetTransform(vg);
		if (!setFont(vg)) {
			nvgRestore(vg);
			return;
		}
		float lh = 0.f;
		nvgTextMetrics(vg, nullptr, nullptr, &lh);
		if (lh > 1.f)
			lineH = lh;
		rows.clear();
		const char* base = text.c_str();
		const char* p = base;
		const char* end = base + text.size();
		NVGtextRow buf[64];
		while (p < end) {
			int n = nvgTextBreakLines(vg, p, end, std::max(20.f, textW()), buf, 64);
			if (n <= 0)
				break;
			for (int i = 0; i < n; i++)
				rows.push_back({(int) (buf[i].start - base), (int) (buf[i].end - base), (int) (buf[i].next - base)});
			const char* next = buf[n - 1].next;
			if (next <= p)
				break;
			p = next;
		}
		// a trailing newline starts an empty last row
		if (rows.empty() || (!text.empty() && text.back() == '\n'))
			rows.push_back({(int) text.size(), (int) text.size(), (int) text.size()});
		nvgRestore(vg);
		laidText = text;
		laidWidth = box.size.x;
	}

	int rowOf(int pos) {
		for (int r = 0; r < (int) rows.size(); r++) {
			if (pos < rows[r].next || r == (int) rows.size() - 1)
				return r;
			if (pos <= rows[r].end && rows[r].next == rows[r].end)
				return r;
		}
		return 0;
	}

	/** x of a text position within its row. */
	float xOf(NVGcontext* vg, int r, int pos) {
		const Row& row = rows[r];
		if (pos <= row.start)
			return 0.f;
		const char* base = text.c_str();
		return nvgTextBounds(vg, 0, 0, base + row.start, base + std::min(pos, row.end), nullptr);
	}

	/** Text position nearest to x in row r. */
	int posAt(NVGcontext* vg, int r, float x) {
		const Row& row = rows[r];
		const char* base = text.c_str();
		int best = row.start;
		float bestD = 1e9f;
		NVGglyphPosition g[512];
		int n = nvgTextGlyphPositions(vg, 0, 0, base + row.start, base + row.end, g, 512);
		for (int i = 0; i <= n; i++) {
			float gx = i < n ? g[i].minx : (n > 0 ? g[n - 1].maxx : 0.f);
			int pos = i < n ? (int) (g[i].str - base) : row.end;
			float d = std::fabs(gx - x);
			if (d < bestD) {
				bestD = d;
				best = pos;
			}
		}
		return best;
	}

	void ensureCursorVisible() {
		int r = rowOf(cursor);
		float y = r * lineH;
		if (y < scroll)
			scroll = y;
		else if (y + lineH > scroll + viewH())
			scroll = y + lineH - viewH();
		scroll = clamp(scroll, 0.f, maxScroll());
	}

	void step() override {
		relayout(APP->window->vg);
		if (cursor != lastCursor || text != lastText) {
			lastCursor = cursor;
			lastText = text;
			ensureCursorVisible();
		}
		scroll = clamp(scroll, 0.f, maxScroll());
		app::LedDisplayTextField::step();
	}

	void draw(const DrawArgs& args) override {
		Widget::draw(args);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1) {
			NVGcontext* vg = args.vg;
			relayout(vg);
			nvgSave(vg);
			nvgScissor(vg, 0, 0, box.size.x, box.size.y);
			if (setFont(vg)) {
				bool selected = APP->event->getSelectedWidget() == this;
				int selA = std::min(cursor, selection), selB = std::max(cursor, selection);
				int first = std::max(0, (int) (scroll / lineH));
				int last = std::min((int) rows.size() - 1, (int) ((scroll + viewH()) / lineH) + 1);
				const char* base = text.c_str();
				for (int r = first; r <= last; r++) {
					const Row& row = rows[r];
					float y = PAD + r * lineH - scroll;
					// selection
					if (selected && selA != selB && selA <= row.next && selB >= row.start) {
						float x0 = xOf(vg, r, std::max(selA, row.start));
						float x1 = selB >= row.next ? textW() : xOf(vg, r, std::min(selB, row.end));
						nvgBeginPath(vg);
						nvgRect(vg, PAD + x0, y, std::max(2.f, x1 - x0), lineH);
						nvgFillColor(vg, nvgTransRGBA(ACCENT, 90));
						nvgFill(vg);
					}
					nvgFillColor(vg, color);
					if (row.end > row.start)
						nvgText(vg, PAD, y, base + row.start, base + row.end);
				}
				// caret
				if (selected && !rows.empty()) {
					int r = rowOf(cursor);
					float y = PAD + r * lineH - scroll;
					float x = xOf(vg, r, cursor);
					nvgBeginPath(vg);
					nvgRect(vg, PAD + x - 0.5f, y, 1.5f, lineH);
					nvgFillColor(vg, ACCENT);
					nvgFill(vg);
				}
				if (text.empty() && !selected) {
					nvgFillColor(vg, nvgTransRGBA(color, 110));
					nvgTextBox(vg, PAD, PAD, textW(), placeholder.c_str(), nullptr);
				}
			}
			// scrollbar
			if (maxScroll() > 0.f) {
				float trackX = box.size.x - BAR_W + 1.5f, trackY = PAD, trackH = viewH();
				float thumbH = std::max(18.f, trackH * viewH() / contentH());
				float thumbY = trackY + (trackH - thumbH) * (scroll / maxScroll());
				nvgBeginPath(vg);
				nvgRoundedRect(vg, trackX, trackY, BAR_W - 3.f, trackH, 2.f);
				nvgFillColor(vg, nvgRGBA(255, 255, 255, 18));
				nvgFill(vg);
				nvgBeginPath(vg);
				nvgRoundedRect(vg, trackX, thumbY, BAR_W - 3.f, thumbH, 2.f);
				nvgFillColor(vg, draggingBar ? ACCENT : nvgRGBA(255, 255, 255, 90));
				nvgFill(vg);
			}
			nvgRestore(vg);
		}
		Widget::drawLayer(args, layer);
	}

	int getTextPosition(math::Vec mousePos) override {
		NVGcontext* vg = APP->window->vg;
		relayout(vg);
		if (rows.empty())
			return 0;
		nvgSave(vg);
		nvgResetTransform(vg);
		int pos = 0;
		if (setFont(vg)) {
			int r = clamp((int) std::floor((mousePos.y - PAD + scroll) / lineH), 0, (int) rows.size() - 1);
			pos = posAt(vg, r, mousePos.x - PAD);
		}
		nvgRestore(vg);
		return pos;
	}

	bool onBar(math::Vec p) { return maxScroll() > 0.f && p.x >= box.size.x - BAR_W - 1.f; }

	void onButton(const ButtonEvent& e) override {
		if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS && onBar(e.pos)) {
			// grab the thumb, or jump the view to where the track was clicked
			float trackH = viewH();
			float thumbH = std::max(18.f, trackH * viewH() / contentH());
			float thumbY = PAD + (trackH - thumbH) * (scroll / maxScroll());
			if (e.pos.y < thumbY || e.pos.y > thumbY + thumbH)
				scroll = clamp((e.pos.y - PAD - thumbH / 2) / (trackH - thumbH) * maxScroll(), 0.f, maxScroll());
			draggingBar = true;
			barGrab = e.pos.y;
			e.consume(this);
			return;
		}
		app::LedDisplayTextField::onButton(e);
	}

	void onDragMove(const DragMoveEvent& e) override {
		if (draggingBar) {
			float zoom = getAbsoluteZoom();
			float dy = e.mouseDelta.y / (zoom > 0.f ? zoom : 1.f);
			float trackH = viewH();
			float thumbH = std::max(18.f, trackH * viewH() / contentH());
			if (trackH - thumbH > 1.f)
				scroll = clamp(scroll + dy / (trackH - thumbH) * maxScroll(), 0.f, maxScroll());
			return;
		}
		app::LedDisplayTextField::onDragMove(e);
	}

	void onDragHover(const DragHoverEvent& e) override {
		if (draggingBar) {
			e.consume(this);
			return;
		}
		app::LedDisplayTextField::onDragHover(e);
	}

	void onDragEnd(const DragEndEvent& e) override {
		draggingBar = false;
		app::LedDisplayTextField::onDragEnd(e);
	}

	void onHoverScroll(const HoverScrollEvent& e) override {
		// always take the wheel over the text, so Rack doesn't scroll instead
		scroll = clamp(scroll - e.scrollDelta.y, 0.f, maxScroll());
		e.consume(this);
	}

	/** Moves the cursor by whole rows, keeping its x. */
	void moveRows(int delta, bool extend) {
		NVGcontext* vg = APP->window->vg;
		relayout(vg);
		if (rows.empty())
			return;
		nvgSave(vg);
		nvgResetTransform(vg);
		if (setFont(vg)) {
			int r = rowOf(cursor);
			float x = xOf(vg, r, cursor);
			int nr = clamp(r + delta, 0, (int) rows.size() - 1);
			cursor = (nr == r && delta < 0) ? rows[0].start : (nr == r && delta > 0) ? (int) text.size() : posAt(vg, nr, x);
			if (!extend)
				selection = cursor;
		}
		nvgRestore(vg);
	}

	void onSelectKey(const SelectKeyEvent& e) override;
};

struct EditorButton : OpaqueWidget {
	CymatixEditor* module = nullptr;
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
	CymatixEditor* module = nullptr;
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
	std::string loadedCode;   // what the field last took from Cymatix
	Cymatix* linked = nullptr;

	EditorWidget(CymatixEditor* module) {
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
		field->placeholder = "Place beside Cymatix (or beside Scenes next to Cymatix).\nThe running patch shows here; Ctrl+Enter runs your edit.";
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
		CymatixEditor* m = dynamic_cast<CymatixEditor*>(module);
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
		// logo: on the button row, its centre three quarters of the way across
		logo->box.pos = Vec(box.size.x * ED_LOGO_X - logo->box.size.x / 2, mm2px(ED_BTN_Y + ED_BTN_H / 2) - logo->box.size.y / 2);
	}

	void run() {
		CymatixEditor* m = dynamic_cast<CymatixEditor*>(module);
		Cymatix* h = m ? m->findCymatix() : nullptr;
		if (!h)
			return;
		std::string code = field->getText();
		h->bridge.submitCode(code);
		loadedCode = code;
		seenCode = h->bridge.codeChangeSerial();
	}

	void revert() {
		CymatixEditor* m = dynamic_cast<CymatixEditor*>(module);
		Cymatix* h = m ? m->findCymatix() : nullptr;
		if (!h)
			return;
		loadedCode = h->bridge.getCode();
		field->setText(loadedCode);
		seenCode = h->bridge.codeChangeSerial();
	}

	bool edited() { return field->getText() != loadedCode; }

	void step() override {
		CymatixEditor* m = dynamic_cast<CymatixEditor*>(module);
		if (m) {
			int l = themeIsLight(m->panelTheme);
			if (l != shownLight) {
				shownLight = l;
				logo->setSvg(Svg::load(asset::plugin(pluginInstance, l ? "res/Editor-logo-light.svg" : "res/Editor-logo.svg")));
				layout();
			}
			Cymatix* h = m->findCymatix();
			if (h != linked) {
				linked = h;
				seenCode = (uint32_t) -1;
			}
			// take new code from Cymatix (a pad press, a browser edit, Randomize)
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
		CymatixEditor* m = dynamic_cast<CymatixEditor*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Editor"));
		menu->addChild(createMenuItem("Run", "Ctrl+Enter", [=]() { run(); }, !m->findCymatix()));
		menu->addChild(createMenuItem("Revert to the running patch", "", [=]() { revert(); }, !m->findCymatix()));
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
		menu->addChild(createMenuLabel("Wheel, scrollbar, arrows and Page Up/Down scroll"));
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
		bool shift = mods == GLFW_MOD_SHIFT;
		if ((e.key == GLFW_KEY_UP || e.key == GLFW_KEY_DOWN) && (mods == 0 || shift)) {
			moveRows(e.key == GLFW_KEY_UP ? -1 : 1, shift);
			e.consume(this);
			return;
		}
		if ((e.key == GLFW_KEY_PAGE_UP || e.key == GLFW_KEY_PAGE_DOWN) && (mods == 0 || shift)) {
			int page = std::max(1, (int) (viewH() / lineH) - 1);
			moveRows(e.key == GLFW_KEY_PAGE_UP ? -page : page, shift);
			e.consume(this);
			return;
		}
		if ((e.key == GLFW_KEY_HOME || e.key == GLFW_KEY_END) && (mods & RACK_MOD_CTRL)) {
			cursor = e.key == GLFW_KEY_HOME ? 0 : (int) text.size();
			if (!(mods & GLFW_MOD_SHIFT))
				selection = cursor;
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
	Cymatix* h = module ? module->findCymatix() : nullptr;
	if (!module)
		msg = "edit Cymatix code inside Rack";
	else if (!h)
		msg = "place beside Cymatix or Scenes";
	else if (!h->live())
		msg = h->renderMode == RENDER_MODULE ? "starting the patch" : "press OPEN on Cymatix to start the browser view";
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

Model* modelEditor = createModel<CymatixEditor, EditorWidget>("CymatixEditor");
