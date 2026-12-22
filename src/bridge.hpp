// Cymatix bridge: a tiny HTTP + WebSocket server bound to 127.0.0.1,
// used by the browser renderer.
//
// It serves the visualizer page (res/web) to a local browser, streams the
// module's CV inputs to the page, and takes back output voltages, the Hydra
// code (so it is saved in the Rack patch) and small preview frames.
//
// This file has no Rack dependency so it can be tested on its own.
#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace hb {

static const int NUM_IN = 8;
static const int NUM_KNOB = 4;
static const int NUM_OUT = 4;
static const int MAX_PREVIEW = 1024;  // max preview edge in pixels

struct Frame {
	int w = 0;
	int h = 0;
	std::vector<uint8_t> rgba;
	uint32_t serial = 0;
};

struct Conn;

struct Bridge {
	// Set before start(): folder holding index.html, bridge.js, hydra-synth.js
	std::string webRoot;

	// ---- Rack -> page (written by the audio thread, read by the server thread)
	std::atomic<float> cv[NUM_IN];
	std::atomic<bool> cvConnected[NUM_IN];
	std::atomic<float> knob[NUM_KNOB];
	std::atomic<float> bpm{0.f};        // 0 = no clock patched
	std::atomic<double> beats{0.0};     // clock count + phase since reset
	std::atomic<uint32_t> resets{0};    // increments on every RESET trigger
	std::atomic<float> sendRate{120.f}; // state messages per second

	// ---- page -> Rack
	std::atomic<float> out[NUM_OUT];

	// ---- status
	std::atomic<int> port{0};        // bound port, 0 when stopped
	std::atomic<int> clients{0};     // open WebSocket connections
	std::atomic<float> pageFps{0.f}; // reported by the primary page
	std::atomic<bool> running{false};

	Bridge();
	~Bridge();

	/** Binds 127.0.0.1 on `preferredPort`, or the next free one up to +tries. */
	bool start(int preferredPort, int tries = 16);
	void stop();

	/** Code from the patch: stored and pushed to every connected page. */
	void setCode(const std::string& code);
	std::string getCode();
	/** Increments whenever a page sends new code (so the module can mark the patch changed). */
	uint32_t codeEditSerial();
	/** Code edited inside Rack (the Editor expander): pushed and run like setCode,
	and counted as an edit, the same as Ctrl+Shift+Enter in the browser. */
	void submitCode(const std::string& code);
	/** Changes whenever the code changes, from Rack or from a page. */
	uint32_t codeChangeSerial();
	/** The page's last status line ("ran all" or an error). */
	bool getLog(std::string& msg, bool& isError, uint32_t& serial);
	/** Sets the status line (the in-module renderer reports here). */
	void setLog(const std::string& msg, bool isError);

	/** Copies the newest preview frame if it is newer than `serial`. */
	bool copyFrame(Frame& dst, uint32_t serial);

	/** Ask pages for a preview of at most this width (0 turns the preview off). */
	std::atomic<int> previewWidth{256};
	std::atomic<int> previewFps{30};

private:
	std::thread thread;
	std::atomic<bool> quit{false};
	intptr_t listenSock = -1;
	std::vector<Conn*> conns;
	int nextConnId = 1;
	int primaryId = 0;

	std::mutex codeMutex;
	std::string code;
	uint32_t codePushSerial = 0;   // bumped by setCode()
	uint32_t codePushedSerial = 0; // what the server thread has sent
	std::atomic<uint32_t> codeEdits{0};

	std::mutex logMutex;
	std::string logMsg;
	bool logErr = false;
	uint32_t logSerial = 0;

	std::mutex frameMutex;
	Frame frame;

	void run();
	void onReadable(Conn* c);
	void handleHttp(Conn* c);
	void handleWsData(Conn* c);
	void handleWsMessage(Conn* c, int opcode, const std::string& msg);
	void sendWs(Conn* c, int opcode, const std::string& payload);
	void sendHello(Conn* c);
	void sendState();
	void choosePrimary();
	void closeConn(Conn* c);
};

// Exposed for tests.
std::string sha1(const std::string& data);
std::string base64(const std::string& data);
std::string wsAcceptKey(const std::string& clientKey);

} // namespace hb
