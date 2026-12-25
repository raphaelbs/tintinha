// The real screens in a fixed order, from Settings > Screen & sound > Test screen.
// Included by ui.cpp after paneltest.h. Every run draws the same content with the
// same pauses, so tools/panel_video.py can compare two videos with each other and
// with the simulator. Nothing here comes from the calendar or the settings.
//
// Each part starts with a full refresh and a black mark in every corner, for the
// script to find the panel in the picture.
#pragma once

namespace paneltour {
using paneltest::ink;
static bool hold(uint32_t ms) { return ink.hold(ms); }
constexpr int PARTS = 5, MARK = 14;
static uint32_t menuMs, listMs;

static void drawCard(int part, const char *what) {
  display.fillScreen(WHT);
  for (int x : {4, 200 - 4 - MARK})
    for (int y : {4, 200 - 4 - MARK}) display.fillRect(x, y, MARK, MARK, BLK);
  textColor(BLK);
  useFont(Font::Bold);
  char title[32];
  snprintf(title, sizeof title, "%d/%d  %s", part, PARTS, what);
  printCentered(title, 18);
}

static bool card(int part, const char *what) {
  compose([&] {
    drawCard(part, what);
    useFont(Font::Regular);
    printCentered((String("v") + fwVersion()).c_str(), 106);
  });
  ink.refresh();
  return hold(2000);
}

// Text and solid ink from edge to edge, then a small change after a full refresh.
// Without help, the first power-up fades the black that nobody drives.
static bool black(int part, bool help) {
  constexpr int x = 80, y = 144, size = 40;  // whole bytes
  const auto draw = [&](bool changed) {
    drawCard(part, help ? "Black, fixed" : "Black, before");
    useFont(Font::Regular);
    for (int i = 0; i < 3; ++i) printCentered("Tintinha 0123456789", 46 + 20 * i);
    display.fillRect(8, 98, 184, 16, BLK);
    for (int i = 0; i < 184; i += 4) display.drawFastVLine(8 + i, 120, 16, BLK);
    display.drawRect(x, y, size, size, BLK);
    if (changed) display.fillRect(x, y, size, size, BLK);
  };
  compose([&] { draw(false); });
  ink.refresh();
  if (!hold(2500)) return false;
  if (help) panel.change([&] { draw(true); });
  else {
    memcpy(panel.before, display._buffer, FRAME_BYTES);
    draw(true);
    panel.clearMasks();
    for (int j = 0; j < FRAME_BYTES; ++j) panel.black[j] = panel.before[j] & ~display._buffer[j];
    ink.scan(epaper154::WHOLE);
  }
  return hold(3500);
}

static const MenuItem items[] = {{S_MEETINGS, "2/3"}, {S_WIFI, "Tintinha"}, {S_SETTINGS}, {S_UPDATES, "v1.0.0"},
                                 {S_INFO, "v1.0.0"}, {S_BATTERY, "80%"}, {S_EXIT}};
constexpr int ITEMS = sizeof items / sizeof items[0];

// Twice around: first with a pause on every item, then as fast as the panel goes.
static bool menu(int part) {
  if (!card(part, "Menu")) return false;
  drawCarousel(nullptr, items, ITEMS, 0, false, 0);
  if (!hold(1500)) return false;
  menuMs = 0;
  for (int i = 1; i <= 2 * ITEMS; ++i) {
    const uint32_t t0 = millis();
    drawCarousel(nullptr, items, ITEMS, i % ITEMS, false, 1);
    menuMs += millis() - t0;
    if (!hold(i < ITEMS ? 700 : i % ITEMS ? 0 : 2500)) return false;  // traces show at the end of a round
  }
  menuMs /= 2 * ITEMS;
  hideMenuKeys();
  return hold(3000);
}

// Ploc opens a list that is longer than the screen. Climb it once, to the start again.
static bool list(int part) {
  if (!card(part, "Ploc")) return false;
  static constexpr Str names[] = {S_SHOW_TITLES, S_START_CHIME, S_TEST_CHIME, S_LANGUAGE, S_ANIMATIONS,
                           S_BATTERY, S_TEST_SCREEN, S_REMINDERS, S_TONES, S_BACK};
  constexpr int n = sizeof names / sizeof names[0];
  static Row rows[n];
  for (int i = 0; i < n; ++i) {
    strlcpy(rows[i].text, tr(names[i]), sizeof rows[i].text);
    strlcpy(rows[i].value, i % 3 ? "" : tr(S_ON), sizeof rows[i].value);
  }
  drawCarousel(nullptr, items, ITEMS, 2, false, 0);
  if (!hold(1500)) return false;
  plocMenu(items[2].label);
  drawList(tr(S_SETTINGS), rows, n, 0, false);
  if (!hold(2500)) return false;
  listMs = 0;
  for (int i = 1; i <= n; ++i) {
    const uint32_t t0 = millis();
    drawList(tr(S_SETTINGS), rows, n, i % n, false);
    if (i < n) listMs += millis() - t0;  // the last one goes around and blinks
    if (!hold(500)) return false;
  }
  listMs /= n - 1;
  hideMenuKeys();
  return hold(3000);
}

// Out of the menu, then a sync asked for with Ploc.
static bool status(int part) {
  if (!card(part, "Status")) return false;
  drawCarousel(nullptr, items, ITEMS, ITEMS - 1, false, 0);
  if (!hold(1500)) return false;
  View v{Screen::Free};
  v.battPct = uiBattPct;
  v.conditions.celsius = 24;
  v.conditions.sky = weather::Sky::PartlyCloudy;
  plocMenu(items[ITEMS - 1].label);
  closeMenuDisplay();
  render(v);
  if (!hold(3500)) return false;
  uiTapped = true;
  renderSyncStart(&v, v);
  if (!hold(1500)) return false;
  render(v);
  return hold(3500);
}

static bool run() {
  return black(1, false) && black(2, true) && menu(3) && list(4) && status(5);
}

static void results() {
  char lines[4][40];
  snprintf(lines[0], sizeof lines[0], "Tintinha v%s", fwVersion());
  snprintf(lines[1], sizeof lines[1], "Full: %lu ms", (unsigned long)ink.fullMs);
  snprintf(lines[2], sizeof lines[2], "Menu: %lu ms", (unsigned long)menuMs);
  snprintf(lines[3], sizeof lines[3], "List: %lu ms", (unsigned long)listMs);
  paneltest::showResults(lines, 4);
}
}  // namespace paneltour

// The same settings for everyone while it runs, so the pictures are the same too.
bool tourPanel(bool (*cancelled)()) {
  epdOn();
  if (!panel.ready()) return false;
  paneltest::leave = cancelled;
  const Settings settings = cfg;
  const int percent = uiBattPct;
  const bool charging = uiCharging, tapped = uiTapped;
  cfg.motion = Motion::On;
  cfg.weatherEnabled = true;
  cfg.batteryDisplay = BatteryDisplay::Both;
  uiBattPct = 80;
  uiCharging = false;
  const bool done = paneltour::run();
  cfg = settings;
  uiBattPct = percent;
  uiCharging = charging;
  uiTapped = tapped;
  epdOn();  // the status screen powers it off
  if (done) paneltour::results();
  uiKnown = done;
  return done;
}
