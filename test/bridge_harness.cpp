// Runs the Hydra bridge without Rack, feeding it fake CV, so the page and the
// protocol can be tested in a browser. Usage:
//   bridge_harness <webRoot> <port> <seconds> [frame.ppm] [code-to-push-at-half-time]
#include "../src/bridge.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>

int main(int argc, char** argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: %s webRoot port seconds [frame.ppm] [pushCodeFile]\n", argv[0]);
		return 2;
	}
	// protocol self-test from RFC 6455
	std::string acc = hb::wsAcceptKey("dGhlIHNhbXBsZSBub25jZQ==");
	printf("accept-key %s %s\n", acc.c_str(), acc == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=" ? "OK" : "WRONG");

	hb::Bridge b;
	b.webRoot = argv[1];
	if (getenv("HB_PREVIEW"))
		b.previewWidth = atoi(getenv("HB_PREVIEW"));
	if (!b.start(atoi(argv[2]))) {
		printf("start failed\n");
		return 1;
	}
	printf("listening on %d\n", b.port.load());
	fflush(stdout);
	double seconds = atof(argv[3]);
	auto t0 = std::chrono::steady_clock::now();
	hb::Frame f;
	bool pushed = false;
	int tick = 0;
	while (true) {
		double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		if (t > seconds)
			break;
		b.cv[0] = (float) (5.0 + 5.0 * std::sin(t * 0.7));  // 0..10 V
		b.cv[1] = (float) (5.0 * std::sin(t * 1.3));        // +/-5 V
		b.cv[2] = 1.0f;
		b.cvConnected[0] = true;
		b.cvConnected[1] = true;
		b.knob[0] = 0.25f;
		b.bpm = 120.f;
		b.beats = t * 2.0;
		if (argc > 5 && !pushed && t > seconds / 2) {
			std::ifstream in(argv[5]);
			std::string code((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			b.setCode(code);
			pushed = true;
			printf("pushed code (%zu bytes)\n", code.size());
		}
		if (b.copyFrame(f, f.serial)) {
		}
		if (++tick % 50 == 0) {
			printf("t=%.1f clients=%d fps=%.0f out=[%.3f %.3f %.3f %.3f] frame=%dx%d #%u\n", t, b.clients.load(), b.pageFps.load(),
				b.out[0].load(), b.out[1].load(), b.out[2].load(), b.out[3].load(), f.w, f.h, f.serial);
			fflush(stdout);
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	std::string code = b.getCode();
	printf("final code (%zu bytes):\n%s\n---\n", code.size(), code.c_str());
	if (argc > 4 && f.w > 0) {
		std::ofstream o(argv[4], std::ios::binary);
		o << "P6\n" << f.w << " " << f.h << "\n255\n";
		for (int i = 0; i < f.w * f.h; i++)
			o.write((const char*) &f.rgba[i * 4], 3);
		printf("wrote %s\n", argv[4]);
	}
	b.stop();
	printf("stopped\n");
	return 0;
}
