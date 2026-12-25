// Patches for a camera, from Settings > Screen & sound > Test screen > Ink.
// Included by ui.cpp. The show itself comes with the panel's library, inktest.h.
#pragma once

namespace paneltest {
static bool (*leave)() = nullptr;
static epaper154::InkTest ink(panel, {
  [] { return leave(); },
  watchMenuKeys,
  [](const char *text) { textColor(BLK); useFont(Font::Bold); at(8, 18); put(text); useFont(Font::Compact); },
  [](int x, int y, const char *text) { at(x, y); put(text); },
});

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
  panel.refresh();
}
}  // namespace paneltest

// `cancelled` tells whether a button is down. Returns false if one stopped the show.
bool testPanel(bool (*cancelled)()) {
  using namespace paneltest;
  epdOn();
  if (!panel.ready()) return false;
  leave = cancelled;
  const bool done = ink.run();
  if (done) {
    char lines[3][40];
    snprintf(lines[0], sizeof lines[0], "Full: %lu ms", (unsigned long)ink.fullMs);
    snprintf(lines[1], sizeof lines[1], "Partial (P): %lu ms", (unsigned long)ink.wholeMs);
    snprintf(lines[2], sizeof lines[2], "Pulse: %lu ms", (unsigned long)ink.shortMs);
    showResults(lines, 3);
  }
  uiKnown = done;  // half-driven ink needs a full refresh
  return done;
}
