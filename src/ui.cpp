// E-paper screens: status (Free / In a meeting / messages) and the menu list.
#include <SPI.h>
#include <Adafruit_GFX.h>
// The fast path below needs GxEPD2's frame buffer and raw command calls, which the
// library keeps private. Only this file includes GxEPD2.
#define private public
#define protected public
#include <GxEPD2_BW.h>
#undef private
#undef protected
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include "app.h"
#include "qrcodegen.h"

static GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> display(
    GxEPD2_154_D67(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));
int uiBattPct = -1;
bool uiCharging = false;
bool uiSyncing = false;
static bool epdPowered = false;
static bool shownKnown = false;  // display buffer == what the panel shows
static int partialCount = 0;

// ---------------------------------------------------------------- fast mask updates
// Adapted from InkBoy's SSD1681 driver (MIT License, Copyright (c) 2026 kuslota,
// github.com/kuslota/esp32-ws154, components/ssd1681_fast/ssd1681_fast.c).
//
// A normal partial refresh drives every pixel and powers the panel's high-voltage
// supply up and down each time. Here, for each update, two masks go into the
// controller's RAM planes: pixels that turn black, and pixels that turn white.
// Every other pixel is held (not driven), so nothing else on screen flickers, and
// the supply stays on between updates (a menu step skips ~2 x 90 ms of power ramp).
//
// The waveform is Waveshare's own 1.54" V2 partial LUT (from their e-Paper repo,
// as InkBoy uses it) with the two "no change" rows zeroed and the main phase length
// set per call. It's loaded with the volatile LUT command 0x32 only; never 0x30,
// which would program the controller's one-time memory.
static const uint8_t WS_PARTIAL[159] = {
    0x00,0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x80,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x40,0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x0f,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x22,0x22,0x22,0x22,0x22,0x22,0x00,0x00,0x00,0x02,0x17,0x41,
    0xb0,0x32,0x28,
};
constexpr int FRAME_BYTES = 200 / 8 * 200;
constexpr uint8_t FRAMES_MENU = 10;    // main phase, ~20 ms per frame
constexpr uint8_t FRAMES_STATIC = 15;  // full stock strength for images that stay up
static bool fastOn = false;
static uint8_t fastFrames = 0;
static uint8_t *prevFrame = nullptr, *maskB = nullptr, *maskW = nullptr;

static void fcmd(uint8_t c) { display.epd2._writeCommand(c); }
static void fdata(const uint8_t *d, uint16_t n) { display.epd2._writeData(d, n); }
static void fbyte(uint8_t c, uint8_t d) { fcmd(c); display.epd2._writeData(d); }
static void fwait() { display.epd2._waitWhileBusy("fast", 1000); }
static void factivate(uint8_t control) { fbyte(0x22, control); fcmd(0x20); fwait(); }

static bool fastBuffers() {
  if (!prevFrame) {
    prevFrame = (uint8_t *)malloc(FRAME_BYTES);
    maskB = (uint8_t *)malloc(FRAME_BYTES);
    maskW = (uint8_t *)malloc(FRAME_BYTES);
  }
  return prevFrame && maskB && maskW;
}

static void fastBegin(uint8_t frames) {
  if (fastOn && fastFrames == frames) return;
  if (fastOn) factivate(0x03);  // analog off before reloading the LUT
  fcmd(0x12);  // software reset: registers to defaults, RAM kept
  delay(10);
  fwait();
  const uint8_t gates[] = {199, 0, 0};
  fcmd(0x01); fdata(gates, 3);
  fbyte(0x11, 0x03);  // same RAM layout as GxEPD2: X then Y increasing
  const uint8_t xw[] = {0, 24}, yw[] = {0, 0, 199, 0};
  fcmd(0x44); fdata(xw, 2);
  fcmd(0x45); fdata(yw, 4);
  fbyte(0x18, 0x80);  // internal temperature sensor
  uint8_t lut[153];
  memcpy(lut, WS_PARTIAL, sizeof lut);
  lut[1] = lut[37] = 0;  // HOLD rows: unchanged pixels get no drive
  lut[60] = frames;
  fcmd(0x32); fdata(lut, sizeof lut);
  fwait();
  fbyte(0x3F, WS_PARTIAL[153]);
  fbyte(0x03, WS_PARTIAL[154]);
  fcmd(0x04); fdata(WS_PARTIAL + 155, 3);
  fbyte(0x2C, WS_PARTIAL[158]);
  const uint8_t opts[10] = {0};  // RAM ping-pong off: we write both planes every scan
  fcmd(0x37); fdata(opts, sizeof opts);
  fbyte(0x3C, 0x80);
  factivate(0xC0);  // analog on, and it stays on between scans
  fastOn = true;
  fastFrames = frames;
}

// Analog off, and make GxEPD2 set the controller up again from scratch.
static void fastEnd() {
  if (!fastOn) return;
  factivate(0x03);
  fastOn = false;
  display.epd2._init_display_done = false;
  display.epd2._power_is_on = false;
}

// Drives only the pixels that differ between `from` and the display buffer.
static void fastScan(const uint8_t *from, uint8_t frames) {
  const uint8_t *to = display._buffer;  // bit set = white
  bool any = false;
  for (int i = 0; i < FRAME_BYTES; i++) {
    maskB[i] = from[i] & ~to[i];  // white -> black
    maskW[i] = ~from[i] & to[i];  // black -> white
    any |= maskB[i] | maskW[i];
  }
  if (!any) return;
  fastBegin(frames);
  const uint8_t zero[2] = {0, 0};
  fbyte(0x4E, 0); fcmd(0x4F); fdata(zero, 2);
  fcmd(0x26); fdata(maskB, FRAME_BYTES);  // R plane: drive black
  fbyte(0x4E, 0); fcmd(0x4F); fdata(zero, 2);
  fcmd(0x24); fdata(maskW, FRAME_BYTES);  // BW plane: drive white
  factivate(0x0C);  // display with the loaded LUT; no power ramp, no LUT reload
}

// ---------------------------------------------------------------- panel power
void epdOn() {
  if (epdPowered) return;
  digitalWrite(PIN_EPD_PWR, LOW);
  delay(10);
  SPI.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);
  display.init(0, true, 10, false);
  display.setRotation(0);
  epdPowered = true;
  shownKnown = false;
  partialCount = 0;
}

void epdOff() {
  if (!epdPowered) return;
  fastEnd();
  display.hibernate();
  SPI.end();
  digitalWrite(PIN_EPD_PWR, HIGH);
  epdPowered = false;
  shownKnown = false;
}

// Draws into the frame buffer without touching the panel.
static void compose(const std::function<void()> &draw) {
  display.setFullWindow();
  draw();
}

static void fullRefresh() {
  fastEnd();
  display.display(false);
  shownKnown = true;
  partialCount = 0;
}

static void present(bool full, const std::function<void()> &draw) {
  // Every 20 fast updates, a full refresh clears the ghosting they leave behind.
  const bool fast = !full && shownKnown && ++partialCount <= 20 && fastBuffers();
  if (fast) memcpy(prevFrame, display._buffer, FRAME_BYTES);
  compose(draw);
  if (fast) fastScan(prevFrame, FRAMES_MENU);
  else fullRefresh();
}

// ---------------------------------------------------------------- text helpers
static uint16_t textWidth(const char *s) {
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  return w;
}

static void printCentered(const char *s, int y) {
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(s, 0, y, &x1, &y1, &w, &h);
  display.setCursor((200 - (int)w) / 2 - x1, y);
  display.print(s);
}

// Cut to fit maxW, adding ".." when shortened.
static String fit(const char *text, int maxW) {
  String s(text);
  if (textWidth(s.c_str()) <= maxW) return s;
  while (s.length() && textWidth((s + "..").c_str()) > maxW) s.remove(s.length() - 1);
  return s + "..";
}

// Greedy word wrap; the last allowed line ends with "..." if text remains.
static int printWrapped(const char *text, int x, int y, int maxW, int lineH, int maxLines) {
  String s(text);
  int pos = 0, lines = 0;
  const int len = s.length();
  while (pos < len && lines < maxLines) {
    int end = pos;
    String line;
    for (;;) {
      int sp = s.indexOf(' ', end + (end > pos ? 1 : 0));
      if (sp < 0) sp = len;
      String cand = s.substring(pos, sp);
      if (textWidth(cand.c_str()) > maxW) break;
      line = cand;
      end = sp;
      if (sp >= len) break;
    }
    if (line.isEmpty()) {  // one word wider than the line: hard cut
      end = pos + 1;
      while (end < len && textWidth(s.substring(pos, end + 1).c_str()) <= maxW) end++;
      line = s.substring(pos, end);
    }
    if (lines == maxLines - 1 && end < len) {
      while (line.length() && textWidth((line + "...").c_str()) > maxW) line.remove(line.length() - 1);
      line += "...";
    }
    display.setCursor(x, y + lines * lineH);
    display.print(line);
    lines++;
    pos = end;
    while (pos < len && s[pos] == ' ') pos++;
  }
  return lines;
}

constexpr int BAR_H = 20;

static int shownPct() { return uiBattPct < 0 ? -1 : (uiBattPct + 2) / 5 * 5; }

// Phone-style bar on every screen: title (menus) or signal bars on the left,
// battery percentage + icon on the right.
static void drawStatusBar(const char *title, bool online) {
  display.fillRect(0, 0, 200, BAR_H, GxEPD_BLACK);
  display.setTextColor(GxEPD_WHITE);
  if (title) {
    display.setFont(&FreeSansBold9pt7b);
    display.setCursor(6, 15);
    display.print(title);
  } else {  // 4 signal bars: filled = calendar in sync, outlined = offline
    for (int i = 0; i < 4; i++) {
      const int h = 4 + i * 3, x = 6 + i * 5, y = 16 - h;
      if (online) display.fillRect(x, y, 3, h, GxEPD_WHITE);
      else display.drawRect(x, y, 3, h, GxEPD_WHITE);
    }
    // Status screens are the last thing drawn before deep sleep, so they carry
    // the sleep mark. (While awake, the green LED is on.)
    display.setFont(&FreeSansBold9pt7b);
    display.setCursor(32, 15);
    display.print(uiSyncing ? "Syncing..." : "zZ");
  }
  display.setFont(&FreeSans9pt7b);
  const int pct = shownPct();
  if (pct < 0) {
    display.setCursor(194 - textWidth("USB"), 15);
    display.print("USB");
    return;
  }
  display.drawRect(168, 5, 22, 11, GxEPD_WHITE);
  display.fillRect(190, 8, 2, 5, GxEPD_WHITE);
  display.fillRect(170, 7, 18 * pct / 100, 7, GxEPD_WHITE);
  char t[6];
  snprintf(t, sizeof t, "%d%%", pct);
  const int tx = 164 - textWidth(t);
  display.setCursor(tx, 15);
  display.print(t);
  if (uiCharging) {  // lightning bolt
    const int bx = tx - 11;
    display.fillTriangle(bx + 5, 3, bx, 11, bx + 5, 11, GxEPD_WHITE);
    display.fillTriangle(bx + 3, 9, bx + 8, 9, bx + 3, 17, GxEPD_WHITE);
  }
}

// ---------------------------------------------------------------- status screens
static uint32_t fnv(uint32_t h, const void *p, size_t n) {
  auto b = static_cast<const uint8_t *>(p);
  while (n--) h = (h ^ *b++) * 16777619u;
  return h;
}

uint32_t viewHash(const View &v) {
  uint32_t h = 2166136261u;
  h = fnv(h, &v.screen, 1);
  h = fnv(h, &v.stale, 1);
  h = fnv(h, &v.lowBatt, 1);
  h = fnv(h, &cfg.showTitles, 1);
  h = fnv(h, &uiCharging, 1);
  const int bucket = v.battPct < 0 ? -1 : (v.battPct + 2) / 5;
  h = fnv(h, &bucket, sizeof bucket);
  for (const Event *e : {v.cur, v.next}) {
    if (!e) continue;
    h = fnv(h, &e->s, 8);  // start + end
    h = fnv(h, e->t, strlen(e->t));
    const char *dl = dayLabel(e->s, v.now);  // "Tomorrow" becomes "" at midnight
    h = fnv(h, dl, strlen(dl));
  }
  if (v.screen == Screen::NoData) h = fnv(h, st.lastErr, strlen(st.lastErr));
  return h;
}

static void drawFooter(const View &v, uint16_t fg) {
  display.setFont(nullptr);
  display.setTextColor(fg);
  char t[8] = "--:--";
  if (st.lastSyncOk) fmtTime(st.lastSyncOk, t, sizeof t);
  char msg[48] = "";
  if (v.stale) snprintf(msg, sizeof msg, "! offline since %s", t);
  else if (v.lowBatt) snprintf(msg, sizeof msg, "! low battery");
  if (msg[0]) {
    display.setCursor(6, 190);
    display.print(msg);
  }
}

static void drawFree(const View &v) {
  display.fillScreen(GxEPD_WHITE);
  drawStatusBar(nullptr, !v.stale);
  display.setTextColor(GxEPD_BLACK);
  display.setFont(&FreeSansBold18pt7b);
  display.setCursor(8, 54);
  display.print("Free");
  display.fillRect(0, 64, 200, 3, GxEPD_BLACK);

  if (v.next) {
    char a[8], b[8], times[24];
    fmtTime(v.next->s, a, sizeof a);
    fmtTime(v.next->e, b, sizeof b);
    snprintf(times, sizeof times, "%s - %s", a, b);
    const char *day = dayLabel(v.next->s, v.now);
    display.setFont(&FreeSansBold9pt7b);
    display.setCursor(8, 88);
    display.print(day[0] ? "NEXT, " : "NEXT");
    if (day[0]) display.print(day);
    display.setFont(&FreeSansBold12pt7b);
    display.setCursor(8, 114);
    display.print(times);
    if (cfg.showTitles) {
      display.setFont(&FreeSans9pt7b);
      printWrapped(v.next->t, 8, 138, 186, 20, (v.stale || v.lowBatt) ? 2 : 3);
    }
  } else {
    display.setFont(&FreeSans9pt7b);
    printCentered("No meetings", 118);
    printCentered("coming up", 140);
  }
  drawFooter(v, GxEPD_BLACK);
}

static void drawBusy(const View &v) {
  display.fillScreen(GxEPD_BLACK);
  drawStatusBar(nullptr, !v.stale);
  display.drawFastHLine(0, BAR_H, 200, GxEPD_WHITE);
  display.setTextColor(GxEPD_WHITE);
  display.setFont(&FreeSansBold12pt7b);
  display.setCursor(8, 46);
  display.print("IN A");
  display.setFont(&FreeSansBold18pt7b);
  display.setCursor(6, 80);
  display.print("MEETING");

  char until[8], line[32];
  fmtTime(v.cur->e, until, sizeof until);
  snprintf(line, sizeof line, "until %s", until);
  display.setFont(&FreeSansBold12pt7b);
  display.setCursor(8, 106);
  display.print(line);
  display.fillRect(8, 114, 184, 2, GxEPD_WHITE);

  display.setFont(&FreeSans9pt7b);
  if (cfg.showTitles) printWrapped(v.cur->t, 8, 136, 186, 20, 2);

  if (v.stale || v.lowBatt) {
    drawFooter(v, GxEPD_WHITE);
  } else if (v.next) {
    char t[8], nextLine[64];
    fmtTime(v.next->s, t, sizeof t);
    const char *day = dayLabel(v.next->s, v.now);
    snprintf(nextLine, sizeof nextLine, "Next %s%s%s %s", day, day[0] ? " " : "", t,
             cfg.showTitles ? v.next->t : "");
    display.setFont(&FreeSans9pt7b);
    printWrapped(nextLine, 8, 190, 186, 20, 1);
  }
}

static void drawMessage(const char *title, const char *l1, const char *l2) {
  display.fillScreen(GxEPD_WHITE);
  drawStatusBar(nullptr, false);
  display.setTextColor(GxEPD_BLACK);
  display.setFont(&FreeSansBold12pt7b);
  printCentered(title, 74);
  display.setFont(&FreeSans9pt7b);
  if (l1) printWrapped(l1, 8, 110, 186, 20, 2);
  if (l2) printWrapped(l2, 8, 160, 186, 20, 2);
}

static void drawView(const View &v) {
  uiBattPct = v.battPct;
  switch (v.screen) {
    case Screen::Free: drawFree(v); break;
    case Screen::Busy: drawBusy(v); break;
    case Screen::NoData: drawMessage("Can't sync", st.lastErr, "Press BOOT to retry."); break;
    case Screen::Critical: drawMessage("Charge me", "Battery is almost empty.", "Press a button after charging."); break;
    case Screen::Maintenance: drawMessage("USB mode", "Awake for flashing.", "Sleeps again in 60 s."); break;
  }
}

void render(const View &v) {
  epdOn();
  present(true, [&] { drawView(v); });
  epdOff();
}

// The panel keeps its last image without power, but after deep sleep we don't have
// it in memory. When the screen still shows `from` (same view hash), we can redraw
// it exactly and drive only what differs on the way to `to`: no flash.
void renderSwap(const View &from, bool fromSyncing, const View &to, bool toSyncing) {
  if (!fastBuffers()) {
    uiSyncing = toSyncing;
    render(to);
    uiSyncing = false;
    return;
  }
  epdOn();
  uiSyncing = fromSyncing;
  compose([&] { drawView(from); });
  memcpy(prevFrame, display._buffer, FRAME_BYTES);
  uiSyncing = toSyncing;
  compose([&] { drawView(to); });
  uiSyncing = false;
  fastScan(prevFrame, FRAMES_STATIC);
  shownKnown = true;
  epdOff();
}

// ---------------------------------------------------------------- menu screens
constexpr int ROW_H = 22, VISIBLE_ROWS = 8;

void drawList(const char *title, const Row *rows, int n, int cursor, bool full) {
  present(full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawStatusBar(title, true);

    const int first = constrain(cursor - VISIBLE_ROWS / 2 + 1, 0, max(0, n - VISIBLE_ROWS));
    display.setFont(&FreeSans9pt7b);
    for (int i = first; i < min(n, first + VISIBLE_ROWS); i++) {
      const Row &r = rows[i];
      const int y = BAR_H + 2 + (i - first) * ROW_H;
      const bool sel = i == cursor;
      const uint16_t fg = sel ? GxEPD_WHITE : GxEPD_BLACK;
      if (sel) display.fillRect(0, y, 200, ROW_H, GxEPD_BLACK);
      display.setTextColor(fg);

      int x = 6;
      if (r.check >= 0) {
        display.drawRect(x, y + 5, 12, 12, fg);
        if (r.check) display.fillRect(x + 3, y + 8, 6, 6, fg);
        x += 18;
      }
      int valueW = 0;
      if (r.value[0]) {
        const String v = fit(r.value, 80);
        valueW = textWidth(v.c_str());
        display.setCursor(194 - valueW, y + 16);
        display.print(v);
        valueW += 6;
      }
      display.setCursor(x, y + 16);
      display.print(fit(r.text, 194 - x - valueW));
    }
    // Scroll hints when the list is longer than the screen.
    if (first > 0) display.fillTriangle(194, BAR_H + 3, 190, BAR_H + 7, 198, BAR_H + 7, GxEPD_BLACK);
    if (first + VISIBLE_ROWS < n) display.fillTriangle(194, 198, 190, 194, 198, 194, GxEPD_BLACK);
    if (n == 0) {
      display.setTextColor(GxEPD_BLACK);
      printCentered("Nothing here", 110);
    }
  });
}

void drawLines(const char *title, const char *const *lines, int n, bool full) {
  present(full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawStatusBar(title, true);
    display.setTextColor(GxEPD_BLACK);
    display.setFont(&FreeSans9pt7b);
    for (int i = 0; i < n && i < VISIBLE_ROWS; i++) {
      display.setCursor(6, BAR_H + 18 + i * ROW_H);
      display.print(fit(lines[i], 188));
    }
  });
}

void drawQrScreen(const char *title, const char *qrText, const char *const *lines, int n, bool full) {
  static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(8)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(8)];
  const bool ok = qrcodegen_encodeText(qrText, tmp, qr, qrcodegen_Ecc_LOW, 1, 8, qrcodegen_Mask_AUTO, true);
  present(full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawStatusBar(title, true);
    int bottom = BAR_H + 4;
    if (ok) {
      const int size = qrcodegen_getSize(qr);
      const int scale = max(1, min(4, 124 / size));
      const int px = size * scale, x0 = (200 - px) / 2, y0 = BAR_H + 6;
      for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
          if (qrcodegen_getModule(qr, x, y)) display.fillRect(x0 + x * scale, y0 + y * scale, scale, scale, GxEPD_BLACK);
      bottom = y0 + px;
    }
    display.setTextColor(GxEPD_BLACK);
    display.setFont(&FreeSans9pt7b);
    for (int i = 0; i < n; i++) printCentered(lines[i], bottom + 20 + i * 20);
  });
}
