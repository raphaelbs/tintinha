#pragma once
#include "hardware.h"
#include <functional>

// Fake the phone and radio while exercising the actual / and /save handlers.
#define FPSTR(s) s
#ifndef PROGMEM
#define PROGMEM
#endif
constexpr int HTTP_GET = 1, HTTP_POST = 2;
inline uint32_t esp_random() { return 0; }  // predictable QR payload, host only
struct DNSServer {
  void start(int, const char *, IPAddress) {}
  void processNextRequest() {}
  void stop() {}
};
enum HTTPClientStatus { HC_NONE, HC_WAIT_READ };
struct WebServer {
  explicit WebServer(int) {}
  std::function<void()> get, post, probe;
  bool opened = false, posted = false;
  uint32_t openedAt = 0;
  void on(const char *path, int method, std::function<void()> handler) {
    if (method == HTTP_GET && !strcmp(path, "/")) get = handler;
    if (method == HTTP_POST && !strcmp(path, "/save")) post = handler;
  }
  void onNotFound(std::function<void()> handler) { probe = handler; }
  void begin() { assert(get && post && probe); }
  void stop() {}
  void handleClient() {
    auto &b = sim::board;
    assert(b.hotspot);
    const uint32_t t = b.ms - b.hotspotAt;
    if (!opened) {
      // Without a set time the phone is already there, and never shows as a station.
      if (b.phoneJoins && (!b.phoneOpens || t < b.phoneJoins + b.phoneOpens)) return;
      probe();
      assert(b.submitStatus == 302);
      b.submitStatus = 0;
      get();
      opened = true;
      openedAt = b.ms;
    } else if (!posted && b.ms - openedAt >= (b.phoneJoins ? 3000 : 1) && (!b.cityQuery.isEmpty() || !b.replies.empty())) {
      posted = true;
      post();
      if (b.replies.size() > 1) b.replies.erase(b.replies.begin());
    }
  }
  String arg(const char *key) {
    if (!strcmp(key, "q")) return sim::board.cityQuery;
    auto &reply = sim::board.replies.at(0);
    return reply.count(key) ? String(reply.at(key)) : String();
  }
  void send(int status, const char *, String body) {
    if (opened || status != 200) sim::board.submitStatus = status, sim::board.answer = body;
    else sim::board.form = body;
  }
  void sendHeader(const char *name, String value, bool) {
    assert(strcmp(name, "Location") || value == "http://4.3.2.1/");
  }

protected:
  HTTPClientStatus _currentStatus = HC_NONE;
  unsigned long _statusChange = 0;
  struct { int available() { return 0; } } _currentClient;
  struct { bool hasClient() { return false; } } _server;
  void closeClient() {}
};
