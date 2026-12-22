#include "bridge.hpp"

#ifdef _WIN32
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#include <winsock2.h>
	#include <ws2tcpip.h>
	typedef SOCKET sock_t;
	#define HB_BADSOCK INVALID_SOCKET
	#define hb_closesock closesocket
	static bool wouldBlock() {
		int e = WSAGetLastError();
		return e == WSAEWOULDBLOCK || e == WSAEINTR;
	}
#else
	#include <arpa/inet.h>
	#include <errno.h>
	#include <fcntl.h>
	#include <netinet/in.h>
	#include <netinet/tcp.h>
	#include <sys/select.h>
	#include <sys/socket.h>
	#include <unistd.h>
	typedef int sock_t;
	#define HB_BADSOCK (-1)
	#define hb_closesock ::close
	static bool wouldBlock() {
		return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
	}
#endif

#include <jansson.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#ifdef MSG_NOSIGNAL
	#define HB_SEND_FLAGS MSG_NOSIGNAL
#else
	#define HB_SEND_FLAGS 0
#endif

namespace hb {

static const size_t MAX_IN_BUFFER = 8 * 1024 * 1024;   // per connection
static const size_t MAX_OUT_BUFFER = 4 * 1024 * 1024;  // drop clients this far behind
static const size_t STATE_SKIP_BUFFER = 256 * 1024;    // skip state messages to a slow client

struct Conn {
	sock_t sock = HB_BADSOCK;
	int id = 0;
	bool ws = false;
	bool closeAfterWrite = false;
	bool dead = false;
	std::string in;
	std::string out;
	// fragmented message being assembled
	int msgOpcode = 0;
	std::string msg;
	std::chrono::steady_clock::time_point opened;
};

// ---------------------------------------------------------------- SHA-1 / base64

std::string sha1(const std::string& data) {
	uint32_t h0 = 0x67452301, h1 = 0xEFCDAB89, h2 = 0x98BADCFE, h3 = 0x10325476, h4 = 0xC3D2E1F0;
	std::string m = data;
	uint64_t bitLen = (uint64_t) data.size() * 8;
	m.push_back((char) 0x80);
	while (m.size() % 64 != 56)
		m.push_back((char) 0);
	for (int i = 7; i >= 0; i--)
		m.push_back((char) ((bitLen >> (i * 8)) & 0xFF));
	auto rol = [](uint32_t v, int s) { return (v << s) | (v >> (32 - s)); };
	for (size_t chunk = 0; chunk < m.size(); chunk += 64) {
		uint32_t w[80];
		for (int i = 0; i < 16; i++) {
			const unsigned char* p = (const unsigned char*) m.data() + chunk + i * 4;
			w[i] = ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | (uint32_t) p[3];
		}
		for (int i = 16; i < 80; i++)
			w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
		uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
		for (int i = 0; i < 80; i++) {
			uint32_t f, k;
			if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
			else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
			else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
			else { f = b ^ c ^ d; k = 0xCA62C1D6; }
			uint32_t t = rol(a, 5) + f + e + k + w[i];
			e = d; d = c; c = rol(b, 30); b = a; a = t;
		}
		h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
	}
	std::string out;
	for (uint32_t h : {h0, h1, h2, h3, h4})
		for (int i = 3; i >= 0; i--)
			out.push_back((char) ((h >> (i * 8)) & 0xFF));
	return out;
}

std::string base64(const std::string& data) {
	static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	size_t i = 0;
	for (; i + 2 < data.size(); i += 3) {
		uint32_t v = ((uint8_t) data[i] << 16) | ((uint8_t) data[i + 1] << 8) | (uint8_t) data[i + 2];
		out += tbl[(v >> 18) & 63]; out += tbl[(v >> 12) & 63]; out += tbl[(v >> 6) & 63]; out += tbl[v & 63];
	}
	if (i + 1 == data.size()) {
		uint32_t v = (uint8_t) data[i] << 16;
		out += tbl[(v >> 18) & 63]; out += tbl[(v >> 12) & 63]; out += "==";
	}
	else if (i + 2 == data.size()) {
		uint32_t v = ((uint8_t) data[i] << 16) | ((uint8_t) data[i + 1] << 8);
		out += tbl[(v >> 18) & 63]; out += tbl[(v >> 12) & 63]; out += tbl[(v >> 6) & 63]; out += '=';
	}
	return out;
}

std::string wsAcceptKey(const std::string& clientKey) {
	return base64(sha1(clientKey + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
}

// ---------------------------------------------------------------- helpers

static std::string lower(std::string s) {
	for (char& c : s)
		c = (char) std::tolower((unsigned char) c);
	return s;
}

static std::string trim(const std::string& s) {
	size_t a = s.find_first_not_of(" \t\r\n");
	if (a == std::string::npos)
		return "";
	size_t b = s.find_last_not_of(" \t\r\n");
	return s.substr(a, b - a + 1);
}

static void setNonBlocking(sock_t s) {
#ifdef _WIN32
	u_long mode = 1;
	ioctlsocket(s, FIONBIO, &mode);
#else
	int flags = fcntl(s, F_GETFL, 0);
	fcntl(s, F_SETFL, flags | O_NONBLOCK);
#endif
}

static const char* contentType(const std::string& name) {
	auto ends = [&](const char* ext) {
		size_t n = strlen(ext);
		return name.size() >= n && name.compare(name.size() - n, n, ext) == 0;
	};
	if (ends(".html")) return "text/html; charset=utf-8";
	if (ends(".js")) return "text/javascript; charset=utf-8";
	if (ends(".css")) return "text/css; charset=utf-8";
	if (ends(".svg")) return "image/svg+xml";
	if (ends(".png")) return "image/png";
	if (ends(".ttf")) return "font/ttf";
	if (ends(".txt") || ends(".md")) return "text/plain; charset=utf-8";
	return "application/octet-stream";
}

static bool safeName(const std::string& name) {
	if (name.empty() || name.size() > 64 || name[0] == '.')
		return false;
	for (char c : name) {
		if (!(std::isalnum((unsigned char) c) || c == '.' || c == '-' || c == '_'))
			return false;
	}
	return name.find("..") == std::string::npos;
}

// ---------------------------------------------------------------- Bridge

Bridge::Bridge() {
	for (int i = 0; i < NUM_IN; i++) {
		cv[i] = 0.f;
		cvConnected[i] = false;
	}
	for (int i = 0; i < NUM_KNOB; i++)
		knob[i] = 0.5f;
	for (int i = 0; i < NUM_OUT; i++)
		out[i] = 0.f;
#ifdef _WIN32
	static bool wsaStarted = false;
	if (!wsaStarted) {
		WSADATA wsa;
		if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0)
			wsaStarted = true;
	}
#endif
}

Bridge::~Bridge() {
	stop();
}

bool Bridge::start(int preferredPort, int tries) {
	stop();
	for (int p = preferredPort; p < preferredPort + tries; p++) {
		sock_t s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (s == HB_BADSOCK)
			return false;
		int one = 1;
#ifdef _WIN32
		// Never SO_REUSEADDR on Windows: it lets another process take the port.
		setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*) &one, sizeof(one));
#else
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*) &one, sizeof(one));
#endif
		sockaddr_in addr;
		memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		addr.sin_port = htons((uint16_t) p);
		addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // local machine only
		if (bind(s, (sockaddr*) &addr, sizeof(addr)) == 0 && listen(s, 8) == 0) {
			setNonBlocking(s);
			listenSock = (intptr_t) s;
			port = p;
			quit = false;
			running = true;
			thread = std::thread([this]() { run(); });
			return true;
		}
		hb_closesock(s);
	}
	return false;
}

void Bridge::stop() {
	if (thread.joinable()) {
		quit = true;
		thread.join();
	}
	for (Conn* c : conns) {
		hb_closesock(c->sock);
		delete c;
	}
	conns.clear();
	if (listenSock != -1) {
		hb_closesock((sock_t) listenSock);
		listenSock = -1;
	}
	primaryId = 0;
	clients = 0;
	port = 0;
	running = false;
	for (int i = 0; i < NUM_OUT; i++)
		out[i] = 0.f;
}

void Bridge::setCode(const std::string& newCode) {
	std::lock_guard<std::mutex> lock(codeMutex);
	code = newCode;
	codePushSerial++;
}

std::string Bridge::getCode() {
	std::lock_guard<std::mutex> lock(codeMutex);
	return code;
}

uint32_t Bridge::codeEditSerial() {
	return codeEdits.load();
}

void Bridge::submitCode(const std::string& newCode) {
	{
		std::lock_guard<std::mutex> lock(codeMutex);
		code = newCode;
		codePushSerial++;
	}
	codeEdits++;
}

uint32_t Bridge::codeChangeSerial() {
	std::lock_guard<std::mutex> lock(codeMutex);
	return codePushSerial + codeEdits.load();
}

bool Bridge::getLog(std::string& msg, bool& isError, uint32_t& serial) {
	std::lock_guard<std::mutex> lock(logMutex);
	msg = logMsg;
	isError = logErr;
	serial = logSerial;
	return logSerial > 0;
}

void Bridge::setLog(const std::string& msg, bool isError) {
	std::lock_guard<std::mutex> lock(logMutex);
	if (msg == logMsg && isError == logErr)
		return;
	logMsg = msg;
	logErr = isError;
	logSerial++;
}

bool Bridge::copyFrame(Frame& dst, uint32_t serial) {
	std::lock_guard<std::mutex> lock(frameMutex);
	if (frame.serial == serial || frame.w <= 0)
		return false;
	dst.w = frame.w;
	dst.h = frame.h;
	dst.rgba = frame.rgba;
	dst.serial = frame.serial;
	return true;
}

void Bridge::run() {
	using clock = std::chrono::steady_clock;
	auto nextState = clock::now();
	while (!quit) {
		fd_set rset, wset;
		FD_ZERO(&rset);
		FD_ZERO(&wset);
		sock_t ls = (sock_t) listenSock;
		FD_SET(ls, &rset);
		sock_t maxS = ls;
		for (Conn* c : conns) {
			FD_SET(c->sock, &rset);
			if (!c->out.empty())
				FD_SET(c->sock, &wset);
			maxS = std::max(maxS, c->sock);
		}
		auto now = clock::now();
		long waitUs = (long) std::chrono::duration_cast<std::chrono::microseconds>(nextState - now).count();
		waitUs = std::max(0L, std::min(waitUs, 4000L));
		timeval tv;
		tv.tv_sec = 0;
		tv.tv_usec = waitUs;
		int n = select((int) maxS + 1, &rset, &wset, nullptr, &tv);
		if (n < 0) {
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
			continue;
		}

		// New connections
		if (FD_ISSET(ls, &rset)) {
			for (int k = 0; k < 8; k++) {
				sock_t cs = accept(ls, nullptr, nullptr);
				if (cs == HB_BADSOCK)
					break;
				if (conns.size() >= 32) {
					hb_closesock(cs);
					continue;
				}
				setNonBlocking(cs);
				int one = 1;
				setsockopt(cs, IPPROTO_TCP, TCP_NODELAY, (const char*) &one, sizeof(one));
#ifdef SO_NOSIGPIPE
				setsockopt(cs, SOL_SOCKET, SO_NOSIGPIPE, (const char*) &one, sizeof(one));
#endif
				Conn* c = new Conn;
				c->sock = cs;
				c->id = nextConnId++;
				c->opened = clock::now();
				conns.push_back(c);
			}
		}

		for (Conn* c : conns) {
			if (c->dead)
				continue;
			if (FD_ISSET(c->sock, &rset))
				onReadable(c);
			if (!c->dead && FD_ISSET(c->sock, &wset) && !c->out.empty()) {
				int sent = ::send(c->sock, c->out.data(), (int) std::min(c->out.size(), (size_t) 1 << 20), HB_SEND_FLAGS);
				if (sent > 0)
					c->out.erase(0, (size_t) sent);
				else if (sent < 0 && !wouldBlock())
					c->dead = true;
			}
			if (!c->dead && c->closeAfterWrite && c->out.empty())
				c->dead = true;
			// Idle plain-HTTP connections time out after 10 s
			if (!c->ws && clock::now() - c->opened > std::chrono::seconds(10))
				c->dead = true;
		}

		// Periodic state to the pages
		now = clock::now();
		if (now >= nextState) {
			sendState();
			float rate = std::max(10.f, std::min(sendRate.load(), 500.f));
			nextState = now + std::chrono::microseconds((long) (1e6f / rate));
		}

		// Code pushed from the patch
		{
			std::string pushCode;
			bool push = false;
			{
				std::lock_guard<std::mutex> lock(codeMutex);
				if (codePushedSerial != codePushSerial) {
					codePushedSerial = codePushSerial;
					pushCode = code;
					push = true;
				}
			}
			if (push) {
				json_t* j = json_object();
				json_object_set_new(j, "t", json_string("code"));
				json_object_set_new(j, "code", json_stringn(pushCode.data(), pushCode.size()));
				char* s = json_dumps(j, JSON_COMPACT);
				json_decref(j);
				if (s) {
					for (Conn* c : conns)
						if (c->ws && !c->dead)
							sendWs(c, 0x1, s);
					free(s);
				}
			}
		}

		// Remove dead connections
		bool removed = false;
		for (size_t i = 0; i < conns.size();) {
			if (conns[i]->dead) {
				closeConn(conns[i]);
				conns.erase(conns.begin() + i);
				removed = true;
			}
			else {
				i++;
			}
		}
		if (removed)
			choosePrimary();
	}
}

void Bridge::closeConn(Conn* c) {
	hb_closesock(c->sock);
	delete c;
}

void Bridge::choosePrimary() {
	int count = 0;
	Conn* newest = nullptr;
	bool primaryAlive = false;
	for (Conn* c : conns) {
		if (!c->ws || c->dead)
			continue;
		count++;
		if (!newest || c->id > newest->id)
			newest = c;
		if (c->id == primaryId)
			primaryAlive = true;
	}
	clients = count;
	if (!primaryAlive) {
		primaryId = newest ? newest->id : 0;
		if (newest)
			sendWs(newest, 0x1, "{\"t\":\"primary\",\"v\":true}");
		// Nobody drives the outputs any more
		if (!newest) {
			for (int i = 0; i < NUM_OUT; i++)
				out[i] = 0.f;
			pageFps = 0.f;
		}
	}
}

void Bridge::onReadable(Conn* c) {
	char buf[65536];
	while (true) {
		int n = ::recv(c->sock, buf, sizeof(buf), 0);
		if (n > 0) {
			c->in.append(buf, (size_t) n);
			if (c->in.size() > MAX_IN_BUFFER) {
				c->dead = true;
				return;
			}
			if (n < (int) sizeof(buf))
				break;
		}
		else if (n == 0) {
			c->dead = true;
			return;
		}
		else {
			if (!wouldBlock())
				c->dead = true;
			break;
		}
	}
	if (c->ws)
		handleWsData(c);
	else
		handleHttp(c);
}

void Bridge::handleHttp(Conn* c) {
	size_t end = c->in.find("\r\n\r\n");
	if (end == std::string::npos) {
		if (c->in.size() > 16384)
			c->dead = true;
		return;
	}
	std::string head = c->in.substr(0, end);
	c->in.erase(0, end + 4);

	std::istringstream ss(head);
	std::string requestLine;
	std::getline(ss, requestLine);
	requestLine = trim(requestLine);
	std::string method, path, version;
	{
		std::istringstream rl(requestLine);
		rl >> method >> path >> version;
	}
	std::string host, origin, upgrade, wsKey;
	std::string line;
	while (std::getline(ss, line)) {
		size_t colon = line.find(':');
		if (colon == std::string::npos)
			continue;
		std::string k = lower(trim(line.substr(0, colon)));
		std::string v = trim(line.substr(colon + 1));
		if (k == "host") host = lower(v);
		else if (k == "origin") origin = lower(v);
		else if (k == "upgrade") upgrade = lower(v);
		else if (k == "sec-websocket-key") wsKey = v;
	}

	auto respond = [&](const char* status, const char* type, const std::string& body) {
		std::string r = std::string("HTTP/1.1 ") + status + "\r\n";
		r += std::string("Content-Type: ") + type + "\r\n";
		r += "Content-Length: " + std::to_string(body.size()) + "\r\n";
		r += "Cache-Control: no-cache\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\n\r\n";
		c->out += r;
		c->out += body;
		c->closeAfterWrite = true;
	};

	// Only answer to our own address. This stops other web pages from reaching
	// the bridge through DNS rebinding.
	std::string p = std::to_string(port.load());
	bool hostOk = host == "127.0.0.1:" + p || host == "localhost:" + p;
	if (!hostOk) {
		respond("403 Forbidden", "text/plain", "Forbidden\n");
		return;
	}
	if (method != "GET") {
		respond("405 Method Not Allowed", "text/plain", "Method not allowed\n");
		return;
	}
	size_t q = path.find('?');
	if (q != std::string::npos)
		path = path.substr(0, q);

	if (path == "/ws") {
		bool originOk = origin == "http://127.0.0.1:" + p || origin == "http://localhost:" + p;
		if (upgrade != "websocket" || wsKey.empty() || !originOk) {
			respond("403 Forbidden", "text/plain", "Forbidden\n");
			return;
		}
		std::string r = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n";
		r += "Sec-WebSocket-Accept: " + wsAcceptKey(wsKey) + "\r\n\r\n";
		c->out += r;
		c->ws = true;
		primaryId = c->id;  // the newest page drives the outputs
		// tell the others they are no longer primary
		for (Conn* o : conns)
			if (o != c && o->ws && !o->dead)
				sendWs(o, 0x1, "{\"t\":\"primary\",\"v\":false}");
		sendHello(c);
		int count = 0;
		for (Conn* o : conns)
			if (o->ws && !o->dead)
				count++;
		clients = count;
		if (!c->in.empty())
			handleWsData(c);
		return;
	}

	std::string name = path == "/" ? "index.html" : path.substr(1);
	if (!safeName(name)) {
		respond("404 Not Found", "text/plain", "Not found\n");
		return;
	}
	std::ifstream f(webRoot + "/" + name, std::ios::binary);
	if (!f) {
		respond("404 Not Found", "text/plain", "Not found\n");
		return;
	}
	std::stringstream body;
	body << f.rdbuf();
	respond("200 OK", contentType(name), body.str());
}

void Bridge::sendHello(Conn* c) {
	json_t* j = json_object();
	json_object_set_new(j, "t", json_string("hello"));
	json_object_set_new(j, "primary", json_boolean(c->id == primaryId));
	json_object_set_new(j, "port", json_integer(port.load()));
	json_object_set_new(j, "previewWidth", json_integer(previewWidth.load()));
	json_object_set_new(j, "previewFps", json_integer(previewFps.load()));
	{
		std::lock_guard<std::mutex> lock(codeMutex);
		json_object_set_new(j, "code", json_stringn(code.data(), code.size()));
	}
	char* s = json_dumps(j, JSON_COMPACT);
	json_decref(j);
	if (s) {
		sendWs(c, 0x1, s);
		free(s);
	}
}

void Bridge::sendState() {
	bool any = false;
	for (Conn* c : conns)
		if (c->ws && !c->dead)
			any = true;
	if (!any)
		return;
	char buf[1024];
	int len = snprintf(buf, sizeof(buf), "{\"t\":\"s\",\"cv\":[");
	for (int i = 0; i < NUM_IN; i++)
		len += snprintf(buf + len, sizeof(buf) - len, "%s%.5g", i ? "," : "", cv[i].load(std::memory_order_relaxed));
	len += snprintf(buf + len, sizeof(buf) - len, "],\"con\":[");
	for (int i = 0; i < NUM_IN; i++)
		len += snprintf(buf + len, sizeof(buf) - len, "%s%d", i ? "," : "", cvConnected[i].load(std::memory_order_relaxed) ? 1 : 0);
	len += snprintf(buf + len, sizeof(buf) - len, "],\"k\":[");
	for (int i = 0; i < NUM_KNOB; i++)
		len += snprintf(buf + len, sizeof(buf) - len, "%s%.5g", i ? "," : "", knob[i].load(std::memory_order_relaxed));
	len += snprintf(buf + len, sizeof(buf) - len, "],\"bpm\":%.6g,\"beats\":%.9g,\"rst\":%u,\"pw\":%d,\"pf\":%d}",
		bpm.load(std::memory_order_relaxed), beats.load(std::memory_order_relaxed),
		(unsigned) resets.load(std::memory_order_relaxed), previewWidth.load(), previewFps.load());
	std::string msg(buf, (size_t) std::max(0, std::min(len, (int) sizeof(buf) - 1)));
	for (Conn* c : conns) {
		if (!c->ws || c->dead)
			continue;
		if (c->out.size() > STATE_SKIP_BUFFER)
			continue;  // a slow page skips a few states instead of falling behind
		sendWs(c, 0x1, msg);
	}
}

void Bridge::sendWs(Conn* c, int opcode, const std::string& payload) {
	if (c->out.size() > MAX_OUT_BUFFER) {
		c->dead = true;
		return;
	}
	std::string h;
	h.push_back((char) (0x80 | (opcode & 0x0F)));
	size_t n = payload.size();
	if (n < 126) {
		h.push_back((char) n);
	}
	else if (n < 65536) {
		h.push_back((char) 126);
		h.push_back((char) ((n >> 8) & 0xFF));
		h.push_back((char) (n & 0xFF));
	}
	else {
		h.push_back((char) 127);
		for (int i = 7; i >= 0; i--)
			h.push_back((char) (((uint64_t) n >> (i * 8)) & 0xFF));
	}
	c->out += h;
	c->out += payload;
}

void Bridge::handleWsData(Conn* c) {
	size_t pos = 0;
	const std::string& in = c->in;
	while (true) {
		if (in.size() - pos < 2)
			break;
		uint8_t b0 = (uint8_t) in[pos], b1 = (uint8_t) in[pos + 1];
		bool fin = b0 & 0x80;
		int opcode = b0 & 0x0F;
		bool masked = b1 & 0x80;
		uint64_t len = b1 & 0x7F;
		size_t hdr = 2;
		if (len == 126) {
			if (in.size() - pos < 4)
				break;
			len = ((uint64_t) (uint8_t) in[pos + 2] << 8) | (uint8_t) in[pos + 3];
			hdr = 4;
		}
		else if (len == 127) {
			if (in.size() - pos < 10)
				break;
			len = 0;
			for (int i = 0; i < 8; i++)
				len = (len << 8) | (uint8_t) in[pos + 2 + i];
			hdr = 10;
		}
		if (!masked || len > MAX_IN_BUFFER) {
			c->dead = true;  // browsers always mask; anything else is not ours
			return;
		}
		if (in.size() - pos < hdr + 4 + len)
			break;
		const uint8_t* mask = (const uint8_t*) in.data() + pos + hdr;
		std::string payload(in.data() + pos + hdr + 4, (size_t) len);
		for (size_t i = 0; i < payload.size(); i++)
			payload[i] = (char) (payload[i] ^ mask[i & 3]);
		pos += hdr + 4 + (size_t) len;

		if (opcode == 0x8) {  // close
			sendWs(c, 0x8, "");
			c->closeAfterWrite = true;
			c->ws = false;
			break;
		}
		else if (opcode == 0x9) {  // ping
			sendWs(c, 0xA, payload);
		}
		else if (opcode == 0xA) {  // pong
		}
		else if (opcode == 0x0) {  // continuation
			c->msg += payload;
			if (c->msg.size() > MAX_IN_BUFFER) {
				c->dead = true;
				return;
			}
			if (fin) {
				handleWsMessage(c, c->msgOpcode, c->msg);
				c->msg.clear();
			}
		}
		else if (opcode == 0x1 || opcode == 0x2) {
			if (fin) {
				handleWsMessage(c, opcode, payload);
			}
			else {
				c->msgOpcode = opcode;
				c->msg = payload;
			}
		}
		if (c->dead)
			return;
	}
	c->in.erase(0, pos);
}

void Bridge::handleWsMessage(Conn* c, int opcode, const std::string& msg) {
	bool primary = c->id == primaryId;
	if (opcode == 0x2) {
		// Preview frame: "HBF1" w:u16le h:u16le RGBA...
		if (!primary || msg.size() < 8 || msg.compare(0, 4, "HBF1") != 0)
			return;
		int w = (uint8_t) msg[4] | ((uint8_t) msg[5] << 8);
		int h = (uint8_t) msg[6] | ((uint8_t) msg[7] << 8);
		if (w <= 0 || h <= 0 || w > MAX_PREVIEW || h > MAX_PREVIEW)
			return;
		if (msg.size() != 8 + (size_t) w * h * 4)
			return;
		std::lock_guard<std::mutex> lock(frameMutex);
		frame.w = w;
		frame.h = h;
		frame.rgba.assign(msg.begin() + 8, msg.end());
		frame.serial++;
		return;
	}
	json_error_t err;
	json_t* j = json_loadb(msg.data(), msg.size(), 0, &err);
	if (!j)
		return;
	const char* t = json_string_value(json_object_get(j, "t"));
	if (t && strcmp(t, "o") == 0 && primary) {
		json_t* v = json_object_get(j, "v");
		for (int i = 0; i < NUM_OUT && i < (int) json_array_size(v); i++) {
			json_t* e = json_array_get(v, i);
			if (json_is_number(e)) {
				float volts = (float) json_number_value(e);
				if (volts == volts)  // reject NaN
					out[i] = std::max(-12.f, std::min(volts, 12.f));
			}
		}
		json_t* fps = json_object_get(j, "fps");
		if (json_is_number(fps))
			pageFps = (float) json_number_value(fps);
	}
	else if (t && strcmp(t, "log") == 0 && primary) {
		json_t* s = json_object_get(j, "msg");
		if (json_is_string(s)) {
			std::lock_guard<std::mutex> lock(logMutex);
			logMsg.assign(json_string_value(s), std::min<size_t>(json_string_length(s), 300));
			logErr = json_is_true(json_object_get(j, "err"));
			logSerial++;
		}
	}
	else if (t && strcmp(t, "code") == 0) {
		json_t* s = json_object_get(j, "code");
		if (json_is_string(s)) {
			std::lock_guard<std::mutex> lock(codeMutex);
			code.assign(json_string_value(s), json_string_length(s));
			codeEdits++;
		}
		// Keep the other open pages in step with the editor
		for (Conn* o : conns)
			if (o != c && o->ws && !o->dead)
				sendWs(o, 0x1, msg);
	}
	json_decref(j);
}

} // namespace hb
