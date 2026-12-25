// The bits of Arduino that Adafruit GFX and the fonts need, for a PC. A project
// adds its own clock, pins and buttons on top, in the Arduino.h it puts first in
// the include path. example/Arduino.h is the smallest one that works.
#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using std::max;
using std::min;
using std::abs;
constexpr double PI = 3.141592653589793;
inline double radians(double degrees) { return degrees * PI / 180; }
template <typename T> T constrain(T value, T lo, T hi) { return std::clamp(value, lo, hi); }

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
using Frame = std::array<uint8_t, 5000>;  // bit set = white, left pixel first

// What the simulated panel shows, how it got there, and how long updates take.
struct PanelLog {
  int fullRefreshes = 0;
  int blankings = 0;  // extra passes to white before the first full refresh after init
  int rawScans = 0;  // drives that ignore the drawing, see Panel::drive
  std::vector<uint8_t> levels;  // ink of every pixel after the last one, 0 to 8
  int inks = 0;  // whole-panel black passes, kept out of `frames`
  Frame panel{};  // what one sees
  std::vector<Frame> frames;
  std::vector<uint32_t> shownAt;  // when each frame was complete
  std::vector<Frame> scans;  // individual drives, before the final HOLD
  std::array<int16_t, 40000> netDrive{};
  Frame drivenBlack{}, drivenWhite{};  // every pixel pushed each way in the last burst
  std::vector<size_t> holds;  // where each burst in `scans` ended
  uint32_t scanMs = 0, partialMs = 0, fullRefreshMs = 0;
};

// The project keeps a PanelLog somewhere and says where:
//   inline sim::PanelLog &sim::panelLog() { return ...; }
PanelLog &panelLog();

#ifdef __EMSCRIPTEN__
// In a browser, sim/ink.js turns every frame into shades of ink.
namespace web {
constexpr int FADED = 16;  // black pixels that nobody drove after a full refresh
void frame(int kind, const uint8_t *drawing, const uint8_t *level = nullptr);
}
#endif
}  // namespace sim
