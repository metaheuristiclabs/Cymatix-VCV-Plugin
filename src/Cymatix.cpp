// Cymatix module widgets: panel, preview screen, OPEN button, resize handle, knob.
#include "Cymatix.hpp"
#include "native/NativeEngine.hpp"
#include <map>
#include <thread>

// The faceplate: control section art from res/Cymatix.svg, the extension drawn
// to match, and all labels in Figtree (Rack ignores <text> in panel SVGs).
struct CymatixPanel : Widget {
	Cymatix* module = nullptr;
	widget::SvgWidget* art = nullptr;

	int shownLight = -1;

	CymatixPanel() {
		art = new widget::SvgWidget;
		art->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Cymatix.svg")));
		addChild(art);
	}

	bool light() { return themeIsLight(module ? module->panelTheme : THEME_DARK); }

	void step() override {
		int l = light();
		if (l != shownLight) {
			shownLight = l;
			art->setSvg(Svg::load(asset::plugin(pluginInstance, palette(l).mainSvg)));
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

		text(vg, bold, TYPE_TITLE, P.ink, NVG_ALIGN_LEFT, HP, TITLE_BASELINE, "CYMATIX");

		for (int i = 0; i < 4; i++)
			text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[i], KNOB_Y + GAP_ROGAN, string::f("K%d", i + 1));
		for (int r = 0; r < 2; r++)
			for (int i = 0; i < 4; i++)
				text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[i], CV_Y[r] + GAP_JACK, string::f("CV %d", r * 4 + i + 1));
		text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[0], SYNC_Y + GAP_JACK, "CLK");
		text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[1], SYNC_Y + GAP_JACK, "RST");
		for (int i = 0; i < 4; i++)
			text(vg, reg, TYPE_LABEL, P.ink, NVG_ALIGN_CENTER, COLS[i], OUT_Y + GAP_JACK, string::f("OUT %d", i + 1));

		// under the OPEN button: where the picture is made
		std::string addr = !module || module->renderMode == RENDER_MODULE ? std::string("opens a browser view")
		                   : string::f("127.0.0.1:%d", module->bridge.port.load() ? module->bridge.port.load() : module->preferredPort);
		text(vg, reg, TYPE_NOTE, P.inkSoft, NVG_ALIGN_CENTER, OPEN_X, SYNC_Y + GAP_JACK, addr);
		text(vg, reg, TYPE_NOTE, P.inkSoft, NVG_ALIGN_RIGHT, CONTROL_W - HP, TITLE_BASELINE, "powered by hydra-synth");
	}
};

// Thin meters under the output jacks.
struct OutMeters : TransparentWidget {
	Cymatix* module = nullptr;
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
	Cymatix* module = nullptr;
	bool hovered = false;

	void onEnter(const EnterEvent& e) override { hovered = true; }
	void onLeave(const LeaveEvent& e) override { hovered = false; }

	void onButton(const ButtonEvent& e) override {
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
			if (module)
				module->openInBrowser();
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
			bool on = module && module->live();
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

// Fetches a library a patch loads from the web (Hydra-FCS, say) for the
// in-module renderer, once, into the user folder; later loads read the copy.
struct WebCache {
	struct Job {
		std::string url, path, text, error;
		std::atomic<int> state{0};  // 0 waiting, 1 done, -1 failed
		std::thread thread;
	};
	std::map<int, Job*> jobs;
	int nextId = 1;

	~WebCache() {
		for (auto& kv : jobs) {
			if (kv.second->thread.joinable())
				kv.second->thread.join();
			delete kv.second;
		}
	}

	static std::string cachePath(const std::string& url) {
		uint64_t h = 1469598103934665603ULL;  // FNV-1a
		for (unsigned char c : url)
			h = (h ^ c) * 1099511628211ULL;
		return asset::user(string::f("MetaheuristicLabs/cache/%016llx.js", (unsigned long long) h));
	}

	static bool readText(const std::string& path, std::string& out) {
		FILE* f = std::fopen(path.c_str(), "rb");
		if (!f)
			return false;
		char buf[4096];
		size_t n;
		out.clear();
		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
			out.append(buf, n);
		std::fclose(f);
		return !out.empty();
	}

	int start(const std::string& url) {
		int id = nextId++;
		Job* j = new Job;
		j->url = url;
		j->path = cachePath(url);
		jobs[id] = j;
		if (readText(j->path, j->text)) {
			j->state = 1;
			return id;
		}
		if (url.compare(0, 8, "https://") != 0) {
			j->error = "only https addresses can be loaded";
			j->state = -1;
			return id;
		}
		j->thread = std::thread([j]() {
			system::createDirectories(system::getDirectory(j->path));
			std::string tmp = j->path + ".part";
			if (network::requestDownload(j->url, tmp) && readText(tmp, j->text)) {
				system::rename(tmp, j->path);
				j->state = 1;
			}
			else {
				system::remove(tmp);
				j->error = "download failed";
				j->state = -1;
			}
		});
		return id;
	}

	int poll(int id, std::string& out) {
		auto it = jobs.find(id);
		if (it == jobs.end()) {
			out = "unknown request";
			return -1;
		}
		Job* j = it->second;
		int st = j->state.load();
		if (st == 0)
			return 0;
		if (j->thread.joinable())
			j->thread.join();
		out = st > 0 ? j->text : j->error;
		delete j;
		jobs.erase(it);
		return st;
	}
};

// The resizable preview screen. In the module it also runs the patch.
struct PreviewScreen : OpaqueWidget {
	Cymatix* module = nullptr;
	hb::Frame frame;
	int image = -1;
	int imageW = 0, imageH = 0;
	bool dirty = false;
	NVGcontext* imageVg = nullptr;

	// in-module renderer
	std::unique_ptr<nat::Engine> engine;
	std::unique_ptr<WebCache> web;
	bool engineFailed = false;
	uint32_t codeSerial = 0xffffffff;
	std::string runningCode;
	double lastTime = 0.0;
	int nativeImage = -1;
	unsigned nativeTex = 0;
	int nativeW = 0, nativeH = 0;
	NVGcontext* nativeVg = nullptr;

	~PreviewScreen() {
		if (image >= 0 && imageVg)
			nvgDeleteImage(imageVg, image);
		if (nativeImage >= 0 && nativeVg)
			nvgDeleteImage(nativeVg, nativeImage);
		if (engine)
			engine->releaseGl();
		if (module)
			module->nativeRunning = false;
	}

	void onContextDestroy(const ContextDestroyEvent& e) override {
		// the GL objects go with the context; they are made again on the next frame
		if (engine)
			engine->releaseGl();
		if (nativeImage >= 0 && nativeVg)
			nvgDeleteImage(nativeVg, nativeImage);
		nativeImage = -1;
		image = -1;
		OpaqueWidget::onContextDestroy(e);
	}

	bool startEngine() {
		if (engine)
			return true;
		if (engineFailed)
			return false;
		engine.reset(new nat::Engine);
		web.reset(new WebCache);
		nat::Host host;
		host.nativeRoot = asset::plugin(pluginInstance, "res/native");
		host.webRoot = asset::plugin(pluginInstance, "res/web");
		host.getProcAddress = [](const char* name) { return (void*) glfwGetProcAddress(name); };
		Cymatix* m = module;
		host.log = [m](const std::string& msg, bool err) { m->bridge.setLog(msg, err); };
		WebCache* w = web.get();
		host.fetchStart = [w](const std::string& url) { return w->start(url); };
		host.fetchPoll = [w](int id, std::string& out) { return w->poll(id, out); };
		std::string err;
		if (!engine->init(host, err)) {
			WARN("Cymatix: the in-module renderer did not start: %s", err.c_str());
			module->bridge.setLog("the in-module renderer did not start: " + err, true);
			engine.reset();
			engineFailed = true;
			return false;
		}
		codeSerial = 0xffffffff;
		runningCode.clear();
		lastTime = system::getTime();
		return true;
	}

	// render size: the chosen width, in the screen's shape
	void nativeSize(int& w, int& h) {
		w = NATIVE_WIDTHS[clamp(module->nativeRes, 0, 3)];
		float pad = mm2px(0.6f);
		float bw = box.size.x - 2 * pad, bh = box.size.y - 2 * pad;
		// the patch draws in the screen's own shape, the way a browser window would
		float aspect = (visible && bw > 1.f && bh > 1.f) ? bw / bh : 16.f / 9.f;
		aspect = clamp(aspect, 0.25f, 4.f);
		h = clamp((int) std::round(w / aspect), 16, 2048);
	}

	void stepNative() {
		if (!startEngine())
			return;
		// new code from the patch, the Editor or Scenes
		uint32_t serial = module->bridge.codeChangeSerial();
		if (serial != codeSerial) {
			codeSerial = serial;
			std::string code = module->bridge.getCode();
			if (code.find_first_not_of(" \t\r\n") == std::string::npos) {
				code = nat::DEFAULT_CODE;
				module->bridge.setCode(code);
				codeSerial = module->bridge.codeChangeSerial();
			}
			if (code != runningCode) {
				runningCode = code;
				engine->run(code);
			}
		}
		nat::RackState st;
		for (int i = 0; i < hb::NUM_IN; i++) {
			st.cv[i] = module->bridge.cv[i].load(std::memory_order_relaxed);
			st.connected[i] = module->bridge.cvConnected[i].load(std::memory_order_relaxed);
		}
		for (int i = 0; i < hb::NUM_KNOB; i++)
			st.knob[i] = module->bridge.knob[i].load(std::memory_order_relaxed);
		st.bpm = module->bridge.bpm.load();
		st.beats = module->bridge.beats.load();
		st.resets = module->bridge.resets.load();
		double now = system::getTime();
		double dt = (now - lastTime) * 1000.0;
		lastTime = now;
		int w, h;
		nativeSize(w, h);
		engine->frame(dt, st, w, h);
		for (int i = 0; i < hb::NUM_OUT; i++)
			module->bridge.out[i].store(engine->outVolts[i], std::memory_order_relaxed);
		module->nativeRunning = engine->displayTexture() != 0;
		module->nativeFps = engine->fps();
	}

	void step() override {
		if (module && module->renderMode == RENDER_MODULE) {
			stepNative();
		}
		else {
			if (engine) {
				// leaving the in-module renderer: free it, the browser takes over
				engine->releaseGl();
				engine.reset();
				web.reset();
				if (nativeImage >= 0 && nativeVg)
					nvgDeleteImage(nativeVg, nativeImage);
				nativeImage = -1;
				for (int i = 0; i < hb::NUM_OUT; i++)
					module->bridge.out[i].store(0.f);
			}
			if (module)
				module->nativeRunning = false;
			if (module && module->bridge.copyFrame(frame, frame.serial))
				dirty = true;
			if (module && module->previewWidth < 0)
				updateAutoWidth();
		}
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
		// double-click the screen to open the browser view
		if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && module) {
			double now = system::getTime();
			if (now - lastClick < 0.35 && module->renderMode == RENDER_BROWSER)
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

	// Fit: whole picture, letterboxed. Fill: covers the screen, edges cropped.
	// Stretch: covers the screen, aspect ignored.
	void drawPicture(NVGcontext* vg, int img, int iw, int ih) {
		float pad = mm2px(0.6f);
		float bw = box.size.x - 2 * pad, bh = box.size.y - 2 * pad;
		int mode = module->previewScale;
		float w, h;
		if (mode == PREVIEW_STRETCH) {
			w = bw;
			h = bh;
		}
		else {
			float sx = bw / iw, sy = bh / ih;
			float scale = mode == PREVIEW_FILL ? std::max(sx, sy) : std::min(sx, sy);
			w = iw * scale;
			h = ih * scale;
		}
		float x = pad + (bw - w) / 2, y = pad + (bh - h) / 2;
		nvgSave(vg);
		nvgIntersectScissor(vg, pad, pad, bw, bh);
		NVGpaint p = nvgImagePattern(vg, x, y, w, h, 0.f, img, 1.f);
		nvgBeginPath(vg);
		nvgRect(vg, std::max(x, pad), std::max(y, pad), std::min(w, bw), std::min(h, bh));
		nvgFillPaint(vg, p);
		nvgFill(vg);
		nvgRestore(vg);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) {
			OpaqueWidget::drawLayer(args, layer);
			return;
		}
		NVGcontext* vg = args.vg;
		bool native = module && module->renderMode == RENDER_MODULE;
		bool connected = module && !native && module->bridge.clients.load() > 0;
		bool shown = false;
		if (native && engine && engine->displayTexture()) {
			unsigned tex = engine->displayTexture();
			int tw = engine->displayWidth(), th = engine->displayHeight();
			if (nativeImage >= 0 && (tex != nativeTex || tw != nativeW || th != nativeH || nativeVg != vg)) {
				if (nativeVg)
					nvgDeleteImage(nativeVg, nativeImage);
				nativeImage = -1;
			}
			if (nativeImage < 0) {
				// the engine owns the texture; NanoVG only draws it
				nativeImage = nvglCreateImageFromHandleGL2(vg, tex, tw, th, NVG_IMAGE_FLIPY | NVG_IMAGE_NODELETE);
				nativeTex = tex;
				nativeW = tw;
				nativeH = th;
				nativeVg = vg;
			}
			if (nativeImage >= 0) {
				drawPicture(vg, nativeImage, nativeW, nativeH);
				shown = true;
			}
		}
		else if (connected && frame.w > 0) {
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
			drawPicture(vg, image, imageW, imageH);
			shown = true;
		}
		if (!shown) {
			auto semi = font("Figtree-SemiBold.ttf");
			auto reg = font("Figtree-Regular.ttf");
			float cx = box.size.x / 2, cy = box.size.y / 2;
			if (semi && reg && box.size.x > mm2px(20.f)) {
				std::string title = !module ? "cymatix" : native ? "Starting…" : "Press OPEN to start the browser view";
				std::string sub = !module ? "live-coded video in the rack" : native ? "" : module->url();
				if (native && engineFailed)
					title = "The in-module renderer could not start";
				nvgFontFaceId(vg, semi->handle);
				nvgFontSize(vg, mm2px(TYPE_LABEL * NVG_EM));
				nvgFillColor(vg, INK);
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
				nvgText(vg, cx, cy - mm2px(2.f), title.c_str(), nullptr);
				nvgFontFaceId(vg, reg->handle);
				nvgFontSize(vg, mm2px(TYPE_NOTE * NVG_EM));
				nvgFillColor(vg, INK_SOFT);
				nvgText(vg, cx, cy + mm2px(2.6f), sub.c_str(), nullptr);
			}
		}
		// status line
		if (module && shown) {
			auto reg = font("Figtree-Regular.ttf");
			if (reg) {
				nvgFontFaceId(vg, reg->handle);
				nvgFontSize(vg, mm2px(1.7f * NVG_EM));
				nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
				nvgFillColor(vg, nvgTransRGBA(INK, 150));
				std::string s;
				if (native) {
					s = string::f("in the module  %.0f fps", module->nativeFps.load());
				}
				else {
					int n = module->bridge.clients.load();
					s = string::f("%d page%s  %.0f fps", n, n == 1 ? "" : "s", module->bridge.pageFps.load());
				}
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
	Cymatix* module = nullptr;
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
struct CymatixKnob : app::SvgKnob {
	widget::SvgWidget* bg;
	widget::SvgWidget* fg;

	CymatixKnob() {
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

struct CymatixWidget : ModuleWidget {
	CymatixPanel* panel;
	PreviewScreen* screen;
	ResizeHandle* handle;

	CymatixWidget(Cymatix* module) {
		setModule(module);
		box.size = Vec(RACK_GRID_WIDTH * (module ? module->width : DEFAULT_HP), RACK_GRID_HEIGHT);

		panel = new CymatixPanel;
		panel->module = module;
		panel->box.size = box.size;
		addChild(panel);

		screen = new PreviewScreen;
		screen->module = module;
		addChild(screen);

		for (int i = 0; i < hb::NUM_KNOB; i++)
			addParam(createParamCentered<CymatixKnob>(mm2px(Vec(COLS[i], KNOB_Y)), module, Cymatix::KNOB_PARAMS + i));
		for (int r = 0; r < 2; r++)
			for (int i = 0; i < 4; i++)
				addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[i], CV_Y[r])), module, Cymatix::CV_INPUTS + r * 4 + i));
		addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[0], SYNC_Y)), module, Cymatix::CLK_INPUT));
		addInput(createInputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[1], SYNC_Y)), module, Cymatix::RST_INPUT));
		for (int i = 0; i < hb::NUM_OUT; i++)
			addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(COLS[i], OUT_Y)), module, Cymatix::OUT_OUTPUTS + i));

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
		Cymatix* m = dynamic_cast<Cymatix*>(module);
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
		Cymatix* m = dynamic_cast<Cymatix*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Visualizer"));
		menu->addChild(createIndexSubmenuItem("Draw the patch",
			{"In the module (no browser)", "In the browser (adds cameras, audio input, datamosh)"},
			[=]() { return (size_t) m->renderMode; },
			[=](size_t i) { m->setRenderMode((int) i); }));
		if (m->renderMode == RENDER_MODULE) {
			menu->addChild(createIndexSubmenuItem("In-module resolution",
				{"320 px wide", "640 px wide", "960 px wide", "1280 px wide"},
				[=]() { return (size_t) m->nativeRes; },
				[=](size_t i) { m->nativeRes = (int) i; }));
		}
		menu->addChild(createMenuItem("Open in browser", m->renderMode == RENDER_MODULE ? "switches to the browser" : m->url(), [=]() { m->openInBrowser(); }));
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
		if (m->renderMode == RENDER_BROWSER)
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

Model* modelCymatix = createModel<Cymatix, CymatixWidget>("Cymatix");
