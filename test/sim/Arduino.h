#pragma once
// Linux host only. Run the firmware with a deterministic clock and button presses.
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <sys/time.h>

using std::max;
using std::min;
using std::abs;
constexpr double PI = 3.141592653589793;
inline double radians(double degrees) { return degrees * PI / 180; }
template <typename T> T constrain(T value, T lo, T hi) { return std::clamp(value, lo, hi); }

// Use ArduinoJson's standard C++ string support.
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 0
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_ENABLE_PROGMEM 0
struct String : std::string {
  using std::string::string;
  String(const std::string &s) : std::string(s) {}
  String substring(int a, int b) const { return substr(a, b - a); }
  bool isEmpty() const { return empty(); }
  int indexOf(char ch, int from) const { return (int)find(ch, from); }
  int indexOf(const String &s) const { return (int)find(s); }
  void trim() {
    erase(0, find_first_not_of(" \r\n\t"));
    erase(find_last_not_of(" \r\n\t") + 1);
  }
  void remove(int i) { erase(i); }
  bool startsWith(const char *s) const { return find(s) == 0; }
};
inline String operator+(const String &s, int n) { return s + std::to_string(n); }
#define strlcpy(dst, src, n) snprintf(dst, n, "%s", src)
class __FlashStringHelper;
struct Print {
  virtual size_t write(uint8_t) = 0;
  void print(const char *s) { while (*s) write(*s++); }
};

namespace sim {
#ifdef __EMSCRIPTEN__
// Live key edges and a scenario clock independent of display and button timing.
namespace web {
uint32_t now();
void wait(uint32_t ms, bool light = false);
bool pressed(int pin);
constexpr int FADED = 16;  // black pixels that nobody drove after a full refresh
void frame(int kind, const uint8_t *drawing, const uint8_t *level = nullptr);
void audio(const uint8_t *data, size_t bytes);
}
#endif
struct Press { int pin; uint32_t at, duration = 80; };
using Frame = std::array<uint8_t, 5000>;
struct Device {
  uint32_t epoch = 0, ms = 0, timer = 0;
  uint64_t wake = 0, wakeSources = 0;
  bool usb = false, online = true, wifiActive = false;
  int forgotten = -1;
  int adc = 1950, connections = 0, updates = 0;
  uint32_t networkDelay = 0;
  int interruptPin = -1;
  void (*fallingEdge)() = nullptr;
  String events = "[]";
  int timezone = -180, calendarCode = 200;
  int network = -1, weatherCode = 200;
  String ipLocation, cityQuery, cityResults, forecast;
  bool hotspot = false;
  uint32_t hotspotAt = 0;
  uint32_t phoneJoins = 0, phoneLeaves = 0, phoneOpens = 1;  // ms after the hotspot starts, 0 = never
  std::vector<std::string> nearby;  // visible networks, strongest first
  std::vector<std::map<std::string, std::string>> replies;  // the form it sends each time: s, t, p and c
  String form;
  int submitStatus = 0;
  std::vector<String> weatherRequests;
  // The question about sharing reports is already answered with a no.
  std::map<std::string, std::vector<uint8_t>> flash{{"share", {0}}};
  int resetReason = 0;
  std::vector<Press> presses;
  std::vector<int> tones;
  std::vector<int16_t> samples;  // one channel from the latest playback
  int fullRefreshes = 0;
  int blankings = 0;  // extra passes to white before the first full refresh after init
  int rawScans = 0;  // drives of the panel test
  std::vector<uint8_t> levels;  // ink of every pixel after the last one, 0 to 8
  int inks = 0;  // whole-panel black passes, kept out of `frames`
  Frame panel{};
  std::vector<Frame> frames;
  std::vector<uint32_t> shownAt;  // when each frame was complete
  std::vector<Frame> scans;  // individual drives, before the final HOLD
  std::array<int16_t, 40000> netDrive{};
  Frame drivenBlack{}, drivenWhite{};  // every pixel pushed each way in the last burst
  std::vector<size_t> holds;
  uint32_t scanMs = 0, partialMs = 0, fullRefreshMs = 0;
  std::vector<uint32_t> toneTimes;
  uint32_t now() const {
#ifdef __EMSCRIPTEN__
    return web::now();
#else
    return epoch + ms / 1000;
#endif
  }
};
inline Device board;
struct Sleep {};
}  // namespace sim

#define RTC_DATA_ATTR
#define RTC_NOINIT_ATTR
#define IRAM_ATTR
#define settimeofday(tv, zone) ((void)(tv))  // never change the host clock
constexpr int LOW = 0, HIGH = 1, FALLING = 2, OUTPUT = 1, INPUT_PULLUP = 2, ADC_11db = 0;
inline uint32_t millis() { return sim::board.ms; }
inline void delay(uint32_t ms) {
#ifdef __EMSCRIPTEN__
  sim::web::wait(ms);
#else
  auto &d = sim::board;
  if (d.fallingEdge)
    for (auto p : d.presses)
      if (p.pin == d.interruptPin && p.at > d.ms && p.at - d.ms <= ms) d.fallingEdge();
  d.ms += ms;
#endif
}
inline void delayMicroseconds(int) {}
inline int digitalRead(int pin) {
#ifdef __EMSCRIPTEN__
  return sim::web::pressed(pin) ? LOW : HIGH;
#else
  for (auto p : sim::board.presses)
    if (pin == p.pin && millis() - p.at < p.duration) return LOW;
  return HIGH;
#endif
}
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void analogSetPinAttenuation(int, int) {}
inline int analogReadMilliVolts(int) { return sim::board.adc; }
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void attachInterrupt(int pin, void (*handler)(), int edge) {
  assert(edge == FALLING && !sim::board.fallingEdge);
  sim::board.interruptPin = pin;
  sim::board.fallingEdge = handler;
}
inline void detachInterrupt(int pin) {
  assert(sim::board.interruptPin == pin);
  sim::board.interruptPin = -1;
  sim::board.fallingEdge = nullptr;
}
inline struct SerialPort {
  void begin(int) {}
  void flush() {}
  void printf(const char *, ...) {}
  bool isPlugged() { return sim::board.usb; }
#ifdef __EMSCRIPTEN__
  // The browser console is always attached. Do not stall GPIO sampling
  // for 1.5 s waiting for a USB log reader on every simulated power-on.
  operator bool() { return true; }
#else
  operator bool() { return isPlugged(); }
#endif
} Serial;
