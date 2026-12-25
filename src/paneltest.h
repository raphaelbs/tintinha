// Patches for a camera, from Settings > Screen & sound > Test screen > Ink.
// Included by ui.cpp. A video of it tells how dark the ink really gets after a
// number of short pulses, and what each update leaves behind. The simulator can
// then be tuned to the panel instead of assuming that eight pulses are even steps.
//
// The patches are as wide as whole bytes. Each one has its number above it.
#pragma once

namespace paneltest {
constexpr int PATCHES = 12, SIZE = 40, STEPS = 6;
constexpr int FULL = 99;  // the ordinary partial update, for reference
constexpr uint8_t COUNTS[PATCHES] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, FULL};
constexpr uint8_t CYCLES[PATCHES] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12};

static bool (*leave)() = nullptr;
static uint32_t fullMs, staticMs, pulseMs;

static int left(int i) { return 8 + i % 4 * 48; }
static int top(int i) { return 40 + i / 4 * 54; }

// False once someone presses a button.
static bool hold(uint32_t ms) {
  for (const uint32_t t0 = millis(); millis() - t0 < ms; delay(5))
    if (leave()) return false;
  return !leave();
}

// A quick tap can end before the panel is done. Listen while it works.
static void refresh() {
  display.epd2.setBusyCallback(watchMenuKeys);
  const uint32_t t0 = millis();
  fullRefresh();
  fullMs = millis() - t0;
  display.epd2.setBusyCallback(nullptr);
}

static void page(int step, const char *what, const uint8_t *numbers, bool black) {
  compose([&] {
    display.fillScreen(WHT);
    textColor(BLK);
    useFont(Font::Bold);
    at(8, 18);
    char title[32];
    snprintf(title, sizeof title, "%d/%d  %s", step, STEPS, what);
    put(title);
    useFont(Font::Compact);
    for (int i = 0; numbers && i < PATCHES; ++i) {
      at(left(i), top(i) - 3);
      char number[4] = "P";
      if (numbers[i] != FULL) snprintf(number, sizeof number, "%d", numbers[i]);
      put(number);
      if (black) display.fillRect(left(i), top(i), SIZE, SIZE, BLK);
    }
  });
  refresh();
}

using Pattern = std::function<bool(int x, int y)>;

// Drives one patch in the next scan. Pixels outside the pattern are not touched.
static void drive(int i, bool black, const Pattern &pattern = nullptr) {
  uint8_t *mask = black ? maskB : maskW;
  for (int y = 0; y < SIZE; ++y)
    for (int x = 0; x < SIZE; ++x)
      if (!pattern || pattern(x, y)) mask[(top(i) + y) * 25 + (left(i) + x) / 8] |= 128 >> (x % 8);
}

static void clearMasks() {
  memset(maskB, 0, FRAME_BYTES);
  memset(maskW, 0, FRAME_BYTES);
}

static void scan(uint8_t frames) {
  display.epd2.setBusyCallback(watchMenuKeys);
  fastBegin(frames);
  // Leave the border alone. It also tells the simulated panel that these scans
  // stop halfway on purpose.
  fbyte(0x3C, 0xC0);
  const uint32_t t0 = millis();
  sendMasks();
  (frames == FRAMES_MOTION ? pulseMs : staticMs) = millis() - t0;
  display.epd2.setBusyCallback(nullptr);
  clearMasks();
}

// How far does the ink get after a number of pulses, in a row or one at a time?
static bool pulses(int step, bool black, uint32_t pause) {
  page(step, black ? (pause ? "W > B  slow" : "W > B") : (pause ? "B > W  slow" : "B > W"), COUNTS, !black);
  if (!hold(1500)) return false;
  drive(PATCHES - 1, black);
  scan(FRAMES_STATIC);
  for (int n = 1; n <= 12; ++n) {
    for (int i = 0; i < PATCHES - 1; ++i)
      if (COUNTS[i] >= n) drive(i, black);
    scan(FRAMES_MOTION);
    if (pause && !hold(pause)) return false;
  }
  return hold(4000);
}

// What is left after drawing and clearing the same squares a number of times?
static bool ghosts(int step, bool shortPulses) {
  page(step, shortPulses ? "Ghost  8 pulses" : "Ghost  P", CYCLES, false);
  if (!hold(1000)) return false;
  const Pattern squares = [](int x, int y) { return (x / 10 + y / 10) % 2 == 0; };
  for (int n = 1; n <= 12; ++n)
    for (bool black : {true, false})
      for (int k = 0; k < (shortPulses ? 8 : 1); ++k) {
        for (int i = 0; i < PATCHES; ++i)
          if (CYCLES[i] >= n) drive(i, black, squares);
        scan(shortPulses ? FRAMES_MOTION : FRAMES_STATIC);
        if (leave()) return false;
      }
  return hold(4000);
}

// Fine details against solid ink, after two pulses, eight and an ordinary update.
static bool details(int step) {
  static const Pattern patterns[] = {
    [](int x, int y) { return x % 4 == 0 && y % 4 == 0; },
    [](int x, int) { return x % 4 == 0; },
    [](int x, int y) { return (x + y) % 2 == 0; },
    [](int, int) { return true; },
  };
  page(step, "Detail  2, 8, P", nullptr, false);
  if (!hold(1000)) return false;
  for (int i = 8; i < 12; ++i) drive(i, true, patterns[i % 4]);
  scan(FRAMES_STATIC);
  for (int n = 1; n <= 8; ++n) {
    for (int i = 0; i < 8; ++i)
      if (n <= (i < 4 ? 2 : 8)) drive(i, true, patterns[i % 4]);
    scan(FRAMES_MOTION);
  }
  return hold(4000);
}

static void showResults(const char lines[][40], int n) {
  compose([&] {
    display.fillScreen(WHT);
    drawHeader(tr(S_TEST_SCREEN));
    textColor(BLK);
    useFont(Font::Regular);
    for (int i = 0; i < n; ++i) { at(8, 52 + 26 * i); put(lines[i]); }
    at(8, 170);
    put(tr(S_PRESS_ANY));
  });
  fullRefresh();
}

static void results() {
  char lines[3][40];
  snprintf(lines[0], sizeof lines[0], "Full: %lu ms", (unsigned long)fullMs);
  snprintf(lines[1], sizeof lines[1], "Partial (P): %lu ms", (unsigned long)staticMs);
  snprintf(lines[2], sizeof lines[2], "Pulse: %lu ms", (unsigned long)pulseMs);
  showResults(lines, 3);
}
}  // namespace paneltest

// `cancelled` tells whether a button is down. Returns false if one stopped the show.
bool testPanel(bool (*cancelled)()) {
  using namespace paneltest;
  epdOn();
  if (!fastBuffers()) return false;
  leave = cancelled;
  clearMasks();
  const bool done = pulses(1, true, 0) && pulses(2, false, 0) && pulses(3, true, 150) &&
                    ghosts(4, false) && ghosts(5, true) && details(6);
  if (done) results();
  uiKnown = done;  // half-driven ink needs a full refresh
  return done;
}
