// A short show for a camera. A video of it tells how dark the ink really gets after
// a number of short pulses, and what each update leaves behind. The simulated panel
// can then be tuned to a real one instead of assuming that pulses are even steps.
//
// The patches are as wide as whole bytes. Each one has its number above it.
#pragma once
#include "epaper154.h"

namespace epaper154 {
class InkTest {
 public:
  static constexpr int PATCHES = 12, PATCH = 40, STEPS = 6;
  struct Host {
    bool (*leave)();                 // is a button down, or was one tapped?
    void (*poll)(const void *);      // notices taps while the panel is busy
    void (*title)(const char *);     // draws the name of a page, in the top 24 rows
    void (*number)(int x, int y, const char *);  // a small number with its baseline at y
  };
  uint32_t fullMs = 0, wholeMs = 0, shortMs = 0;  // what each update took

  InkTest(Panel &panel, const Host &host) : panel(panel), host(host) {}

  // The panel must be on and ready. False if a button stopped the show. Either way
  // the ink is half driven, so refresh fully before drawing anything else.
  bool run() {
    panel.clearMasks();
    return pulses(1, true, 0) && pulses(2, false, 0) && pulses(3, true, 150) &&
           ghosts(4, false) && ghosts(5, true) && details(6);
  }

  // False once someone presses a button.
  bool hold(uint32_t ms) {
    for (const uint32_t t0 = millis(); millis() - t0 < ms; delay(5))
      if (host.leave()) return false;
    return !host.leave();
  }

  // A quick tap can end before the panel is done. Listen while it works.
  void refresh() {
    panel.whileBusy(host.poll);
    const uint32_t t0 = millis();
    panel.refresh();
    fullMs = millis() - t0;
    panel.whileBusy(nullptr);
  }

  // Drives the masks and nothing else.
  void scan(uint8_t frames) {
    panel.whileBusy(host.poll);
    (frames == SHORT ? shortMs : wholeMs) = panel.drive(frames);
    panel.whileBusy(nullptr);
    panel.clearMasks();
  }

 private:
  static constexpr int FULL = 99;  // the ordinary partial update, for reference
  static constexpr uint8_t COUNTS[PATCHES] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, FULL};
  static constexpr uint8_t CYCLES[PATCHES] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12};
  Panel &panel;
  const Host host;

  static int left(int i) { return 8 + i % 4 * 48; }
  static int top(int i) { return 40 + i / 4 * 54; }

  void page(int step, const char *what, const uint8_t *numbers, bool black) {
    panel.compose([&] {
      panel.gfx.fillScreen(GxEPD_WHITE);
      char title[32];
      snprintf(title, sizeof title, "%d/%d  %s", step, STEPS, what);
      host.title(title);
      for (int i = 0; numbers && i < PATCHES; ++i) {
        char number[4] = "P";
        if (numbers[i] != FULL) snprintf(number, sizeof number, "%d", numbers[i]);
        host.number(left(i), top(i) - 3, number);
        if (black) panel.gfx.fillRect(left(i), top(i), PATCH, PATCH, GxEPD_BLACK);
      }
    });
    refresh();
  }

  using Pattern = std::function<bool(int x, int y)>;

  // Drives one patch in the next scan. Pixels outside the pattern are not touched.
  void drive(int i, bool black, const Pattern &pattern = nullptr) {
    uint8_t *mask = black ? panel.black : panel.white;
    for (int y = 0; y < PATCH; ++y)
      for (int x = 0; x < PATCH; ++x)
        if (!pattern || pattern(x, y)) mask[(top(i) + y) * 25 + (left(i) + x) / 8] |= 128 >> (x % 8);
  }

  // How far does the ink get after a number of pulses, in a row or one at a time?
  bool pulses(int step, bool black, uint32_t pause) {
    page(step, black ? (pause ? "W > B  slow" : "W > B") : (pause ? "B > W  slow" : "B > W"), COUNTS, !black);
    if (!hold(1500)) return false;
    drive(PATCHES - 1, black);
    scan(WHOLE);
    for (int n = 1; n <= 12; ++n) {
      for (int i = 0; i < PATCHES - 1; ++i)
        if (COUNTS[i] >= n) drive(i, black);
      scan(SHORT);
      if (pause && !hold(pause)) return false;
    }
    return hold(4000);
  }

  // What is left after drawing and clearing the same squares a number of times?
  bool ghosts(int step, bool shortPulses) {
    page(step, shortPulses ? "Ghost  8 pulses" : "Ghost  P", CYCLES, false);
    if (!hold(1000)) return false;
    const Pattern squares = [](int x, int y) { return (x / 10 + y / 10) % 2 == 0; };
    for (int n = 1; n <= 12; ++n)
      for (bool black : {true, false})
        for (int k = 0; k < (shortPulses ? 8 : 1); ++k) {
          for (int i = 0; i < PATCHES; ++i)
            if (CYCLES[i] >= n) drive(i, black, squares);
          scan(shortPulses ? SHORT : WHOLE);
          if (host.leave()) return false;
        }
    return hold(4000);
  }

  // Fine details against solid ink, after two pulses, eight and an ordinary update.
  bool details(int step) {
    static const Pattern patterns[] = {
      [](int x, int y) { return x % 4 == 0 && y % 4 == 0; },
      [](int x, int) { return x % 4 == 0; },
      [](int x, int y) { return (x + y) % 2 == 0; },
      [](int, int) { return true; },
    };
    page(step, "Detail  2, 8, P", nullptr, false);
    if (!hold(1000)) return false;
    for (int i = 8; i < 12; ++i) drive(i, true, patterns[i % 4]);
    scan(WHOLE);
    for (int n = 1; n <= 8; ++n) {
      for (int i = 0; i < 8; ++i)
        if (n <= (i < 4 ? 2 : 8)) drive(i, true, patterns[i % 4]);
      scan(SHORT);
    }
    return hold(4000);
  }
};
}  // namespace epaper154
