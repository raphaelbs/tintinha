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
struct WebServer {
  explicit WebServer(int) {}
  std::function<void()> get, post;
  int step = 0;
#ifdef __EMSCRIPTEN__
  const uint32_t opened = sim::board.ms;
  bool posted = false;
#endif
  void on(const char *path, int method, std::function<void()> handler) {
    if (method == HTTP_GET && !strcmp(path, "/")) get = handler;
    if (method == HTTP_POST && !strcmp(path, "/save")) post = handler;
  }
  void onNotFound(std::function<void()>) {}
  void begin() { assert(get && post); }
  void stop() {}
  void handleClient() {
    assert(sim::board.hotspot);
    if (++step == 1) get();
#ifdef __EMSCRIPTEN__
    // Leave time to see the QR code or go back before a fictional phone
    // submits the form.
    if (!posted && sim::board.ms - opened > 5000) {
      posted = true;
      post();
    }
#else
    if (step == 2 && !sim::board.cityQuery.isEmpty()) post();
#endif
  }
  String arg(const char *key) {
#ifdef __EMSCRIPTEN__
    if (!strcmp(key, "s")) return "Guest garden";
    if (!strcmp(key, "p") || !strcmp(key, "c")) return "";
#endif
    assert(!strcmp(key, "q"));
    return sim::board.cityQuery;
  }
  void send(int status, const char *, String body) {
    if (step == 1) sim::board.form = body;
    else sim::board.submitStatus = status;
  }
  void sendHeader(const char *, String, bool) {}
};
