// Hydra module widgets: panel, preview screen, OPEN button, resize handle, knob.
#include "Hydra.hpp"

// The faceplate: control section art from res/Hydra.svg, the extension drawn
// to match, and all labels in Figtree (Rack ignores <text> in panel SVGs).
struct HydraPanel : Widget {
	Hydra* module = nullptr;
	widget::SvgWidget* art = nullptr;

	int shownLight = -1;

	HydraPanel() {
		art = new widget::SvgWidget;
		art->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Hydra.svg")));
		addChild(art);
	}

	bool light() { return themeIsLight(module ? module->panelTheme : THEME_DARK); }

	void step() override {
		int l = light();
		if (l != shownLight) {
			shownLight = l;
			art->setSvg(Svg::load(asset::plugin(pluginInstance, palette(l).hydraSvg)));
		}
		Widget::step();
	}

	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		const Palette& P = palette(light());
		// extension background behind the screen
		nvgBeginPath(vg);
		nvgRect(vg, 0, 0, box.size.x, box.size.y);
		nvgFillColor(vg, P.face);
		nvgFill(vg);

		Widget::draw(args);  // SVG art for the control section

		// a hairline edge so neighbouring dark modules stay apart
		nvgBeginPath(vg);
		nvgRect(vg, 0.5f, 0.5f, box.size.x - 1.f, box.size.y - 1.f);
		nvgStrokeColor(vg, P.faceEdge);
		nvgStrokeWidth(vg, 1.f);
		nvgStroke(vg);

		auto bold = font("Figtree-ExtraBold.ttf");
		auto semi = font("Figtree-SemiBold.ttf");
		auto reg = font("Figtree-Regular.ttf");

		text(vg, bold, TYPE_TITLE, P.ink, NVG_ALIGN_LEFT, HP, TITLE_BASELINE, "HYDRA");

		for (int i = 0; i < 4; i++)
			text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[i], KNOB_Y + GAP_ROGAN, string::f("K%d", i + 1));
		for (int r = 0; r < 2; r++)
			for (int i = 0; i < 4; i++)
				text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[i], CV_Y[r] + GAP_JACK, string::f("CV %d", r * 4 + i + 1));
		text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[0], SYNC_Y + GAP_JACK, "CLK");
		text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[1], SYNC_Y + GAP_JACK, "RST");
		for (int i = 0; i < 4; i++)
			text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[i], OUT_Y + GAP_JACK, string::f("OUT %d", i + 1));

		// address of the visualizer page, under the OPEN button
		std::string addr = module ? string::f("127.0.0.1:%d", module->bridge.port.load() ? module->bridge.port.load() : module->preferredPort)
		                          : string::f("127.0.0.1:%d", DEFAULT_PORT);
		text(vg, reg, TYPE_NOTE, P.inkSoft, NVG_ALIGN_CENTER, OPEN_X, SYNC_Y + GAP_JACK, addr);
		text(vg, reg, TYPE_NOTE, P.inkSoft, NVG_ALIGN_RIGHT, CONTROL_W - HP, TITLE_BASELINE, "powered by hydra-synth");
	}
};

// Thin meters under the output jacks.
struct OutMeters : TransparentWidget {
	Hydra* module = nullptr;
	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1)
			return;
		NVGcontext* vg = args.vg;
		const Palette& P = palette(themeIsLight(module ? module->panelTheme : THEME_DARK));
		for (int i = 0; i < hb::NUM_OUT; i++) {
			float cx = mm2px(COLS[i]);
			float w = mm2px(9.f), h = mm2px(1.0f);
			float y = mm2px(OUT_Y + GAP_JACK + 3.6f);
			nvgBeginPath(vg);
			nvgRoundedRect(vg, cx - w / 2, y, w, h, h / 2);
			nvgFillColor(vg, P.meterBg);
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
		const Palette& P = palette(themeIsLight(module ? module->panelTheme : THEME_DARK));
		nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, mm2px(1.35f));
		nvgFillColor(vg, hovered ? P.plateHover : P.plate);
		nvgFill(vg);
		nvgStrokeColor(vg, hovered ? ACCENT : P.rule);
		nvgStrokeWidth(vg, mm2px(0.169f));
		nvgStroke(vg);
		auto semi = font("Figtree-SemiBold.ttf");
		if (semi) {
			nvgFontFaceId(vg, semi->handle);
			nvgFontSize(vg, mm2px(TYPE_LABEL * NVG_EM));
			nvgFillColor(vg, P.ink);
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
		if (module && module->previewWidth < 0)
			updateAutoWidth();
		OpaqueWidget::step();
	}

	// Auto: ask the page for a preview as wide as the screen really is on the
	// display, counting Rack's zoom and the monitor's pixel ratio, up to 1024 px.
	void updateAutoWidth() {
		int want = 0;
		if (visible && box.size.x > 0.f) {
			float pxPerUnit = getAbsoluteZoom() * APP->window->pixelRatio;
			float pad = mm2px(0.6f);
			float bw = (box.size.x - 2 * pad) * pxPerUnit;
			float bh = (box.size.y - 2 * pad) * pxPerUnit;
			float aspect = frame.w > 0 && frame.h > 0 ? (float) frame.w / frame.h : 16.f / 9.f;
			// width of the picture as drawn: letterboxed for Fit, cropped for Fill
			int mode = module->previewScale;
			float w = mode == PREVIEW_FIT ? std::min(bw, bh * aspect) : mode == PREVIEW_FILL ? std::max(bw, bh * aspect) : bw;
			want = clamp((int) std::round(w / 32.f) * 32, 64, hb::MAX_PREVIEW);
		}
		int cur = module->bridge.previewWidth.load();
		// change only on a real difference, so zooming doesn't resize every frame
		if (want == 0 || cur == 0 || std::abs(want - cur) > cur / 8)
			module->bridge.previewWidth = want;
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
			// Fit: whole picture, letterboxed. Fill: covers the screen, edges cropped.
			// Stretch: covers the screen, aspect ignored.
			float pad = mm2px(0.6f);
			float bw = box.size.x - 2 * pad, bh = box.size.y - 2 * pad;
			int mode = module->previewScale;
			float w, h;
			if (mode == PREVIEW_STRETCH) {
				w = bw;
				h = bh;
			}
			else {
				float sx = bw / imageW, sy = bh / imageH;
				float scale = mode == PREVIEW_FILL ? std::max(sx, sy) : std::min(sx, sy);
				w = imageW * scale;
				h = imageH * scale;
			}
			float x = pad + (bw - w) / 2, y = pad + (bh - h) / 2;
			nvgSave(vg);
			nvgIntersectScissor(vg, pad, pad, bw, bh);
			NVGpaint p = nvgImagePattern(vg, x, y, w, h, 0.f, image, 1.f);
			nvgBeginPath(vg);
			nvgRect(vg, std::max(x, pad), std::max(y, pad), std::min(w, bw), std::min(h, bh));
			nvgFillPaint(vg, p);
			nvgFill(vg);
			nvgRestore(vg);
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
			nvgStrokeColor(args.vg, palette(themeIsLight(module ? module->panelTheme : THEME_DARK)).rule);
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
			// Auto with the screen hidden (12 HP): no preview needed
			if (m->previewWidth < 0 && !screen->visible)
				m->bridge.previewWidth = 0;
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
		menu->addChild(createIndexSubmenuItem("Panel preview",
			{"Auto (sharp at any size)", "Off", "Small (128 px)", "Medium (256 px)", "Large (384 px)", "Extra large (768 px)", "Max (1024 px)"},
			[=]() {
				static const int widths[] = {-1, 0, 128, 256, 384, 768, 1024};
				for (int i = 0; i < 7; i++)
					if (m->previewWidth == widths[i])
						return i;
				return 0;
			},
			[=](size_t i) {
				static const int widths[] = {-1, 0, 128, 256, 384, 768, 1024};
				m->previewWidth = widths[i];
				if (widths[i] >= 0)
					m->bridge.previewWidth = widths[i];
			}));
		menu->addChild(createIndexPtrSubmenuItem("Preview in the screen", {"Fit (whole picture)", "Fill (crop the edges)", "Stretch"}, &m->previewScale));
		menu->addChild(createIndexPtrSubmenuItem("Panel theme", THEME_NAMES, &m->panelTheme));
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
