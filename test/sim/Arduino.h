#pragma once
// Linux host only. Run the firmware with a deterministic clock and button presses.
#include <core.h>
#include <cstdarg>
#include <map>
#include <sys/time.h>

// Use ArduinoJson's standard C++ string support.
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 0
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_ENABLE_PROGMEM 0
namespace sim {
#ifdef __EMSCRIPTEN__
// Live key edges and a scenario clock independent of display and button timing.
namespace web {
uint32_t now();
void wait(uint32_t ms, bool light = false);
bool pressed(int pin);
void audio(const uint8_t *data, size_t bytes);
}
#endif
struct Press { int pin; uint32_t at, duration = 80; };
struct Device : PanelLog {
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
  String form, answer;  // the page it opens and the one it gets after sending the form
  int submitStatus = 0;
  std::vector<String> weatherRequests;
  // The question about sharing reports is already answered with a no.
  std::map<std::string, std::vector<uint8_t>> flash{{"share", {0}}};
  int resetReason = 0;
  std::vector<Press> presses;
  std::vector<int> tones;
  std::vector<int16_t> samples;  // one channel from the latest playback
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
inline PanelLog &panelLog() { return board; }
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
