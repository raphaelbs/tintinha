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
#include <U8g2_for_Adafruit_GFX.h>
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

// ---------------------------------------------------------------- text
// All text goes through U8g2_for_Adafruit_GFX, which draws UTF-8: Latin-1 fonts for
// English, Portuguese, Spanish, French and German, and WenQuanYi (GB2312) for Chinese.
// A string with characters beyond Latin-1 (say, a Chinese meeting title while the
// badge is in Portuguese) switches to the Chinese font by itself.
enum class Font { Small, Regular, Bold, Large, Huge };

// Draws every pixel as a 2x2 block: the big Chinese headline is the 16 px font doubled.
class Scale2 : public Adafruit_GFX {
 public:
  Scale2() : Adafruit_GFX(100, 100) {}
  int ox = 0, oy = 0;
  void drawPixel(int16_t x, int16_t y, uint16_t c) override { ::display.fillRect(ox + 2 * x, oy + 2 * y, 2, 2, c); }
};

static U8G2_FOR_ADAFRUIT_GFX u8g, u8gBig;
static Scale2 scale2;
static Font curFont = Font::Regular;
static int curX = 0, curY = 0;

static bool beyondLatin1(const char *s) {
  for (; *s; s++)
    if ((uint8_t)*s >= 0xC4) return true;  // lead byte of a code point above U+00FF
  return false;
}

static const uint8_t *fontData(Font f, bool cjk) {
  if (cjk) {
    switch (f) {
      case Font::Small: return u8g2_font_wqy12_t_gb2312;
      case Font::Regular:
      case Font::Bold: return u8g2_font_wqy14_t_gb2312;
      default: return u8g2_font_wqy16_t_gb2312;  // Large; Huge is this, doubled
    }
  }
  switch (f) {
    case Font::Small: return u8g2_font_helvR10_tf;
    case Font::Regular: return u8g2_font_helvR12_tf;
    case Font::Bold: return u8g2_font_helvB12_tf;
    case Font::Large: return u8g2_font_helvB18_tf;
    default: return u8g2_font_helvB24_tf;
  }
}

static void textInit() {
  static bool done = false;
  if (done) return;
  u8g.begin(display);
  u8gBig.begin(scale2);
  for (auto *g : {&u8g, &u8gBig}) {
    g->setFontMode(1);  // transparent background
    g->setFontDirection(0);
  }
  done = true;
}

static void useFont(Font f) {
  textInit();
  curFont = f;
}

static void textColor(uint16_t c) {
  textInit();
  u8g.setForegroundColor(c);
  u8gBig.setForegroundColor(c);
}

static void at(int x, int y) { curX = x, curY = y; }

// Picks the font for this string; true when it must be drawn doubled.
static bool pick(const char *s) {
  const bool cjk = langIsCjk() || beyondLatin1(s);
  const bool doubled = cjk && curFont == Font::Huge;
  auto &g = doubled ? u8gBig : u8g;
  g.setFont(fontData(curFont, cjk));
  g.setFontMode(1);  // the library turns transparency off on every font change
  return doubled;
}

static uint16_t textWidth(const char *s) {
  textInit();
  return pick(s) ? 2 * u8gBig.getUTF8Width(s) : u8g.getUTF8Width(s);
}

static void put(const char *s) {
  textInit();
  if (pick(s)) {
    const int a = u8gBig.getFontAscent();
    scale2.ox = curX;
    scale2.oy = curY - 2 * a;
    u8gBig.drawUTF8(0, a, s);
    curX += 2 * u8gBig.getUTF8Width(s);
  } else {
    u8g.drawUTF8(curX, curY, s);
    curX += u8g.getUTF8Width(s);
  }
}
static void put(const String &s) { put(s.c_str()); }

// Steps over one UTF-8 character.
static int nextChar(const String &s, int i) {
  const int len = s.length();
  if (i < len) i++;
  while (i < len && ((uint8_t)s[i] & 0xC0) == 0x80) i++;
  return i;
}

static void popChar(String &s) {
  int i = s.length();
  while (i > 0 && ((uint8_t)s[i - 1] & 0xC0) == 0x80) i--;
  s.remove(i > 0 ? i - 1 : 0);
}

static void printCentered(const char *s, int y) {
  at((200 - (int)textWidth(s)) / 2, y);
  put(s);
}

// Uses `big` if the text fits in maxW, else `small`.
static void fitFont(const char *s, Font big, Font small, int maxW) {
  useFont(big);
  if (textWidth(s) > maxW) useFont(small);
}

// Cut to fit maxW, adding ".." when shortened.
static String fit(const char *text, int maxW) {
  String s(text);
  if (textWidth(s.c_str()) <= maxW) return s;
  while (s.length() && textWidth((s + "..").c_str()) > maxW) popChar(s);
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
    if (line.isEmpty()) {  // one word wider than the line (or no spaces, as in Chinese): hard cut
      end = nextChar(s, pos);
      while (end < len && textWidth(s.substring(pos, nextChar(s, end)).c_str()) <= maxW) end = nextChar(s, end);
      line = s.substring(pos, end);
    }
    if (lines == maxLines - 1 && end < len) {
      while (line.length() && textWidth((line + "...").c_str()) > maxW) popChar(line);
      line += "...";
    }
    at(x, y + lines * lineH);
    put(line);
    lines++;
    pos = end;
    while (pos < len && s[pos] == ' ') pos++;
  }
  return lines;
}

constexpr int BAR_H = 20;

static int shownPct() { return uiBattPct < 0 ? -1 : (uiBattPct + 2) / 5 * 5; }

// Two arrows chasing each other around a circle, white on the black bar.
static void drawSyncIcon(int cx, int cy) {
  for (int r = 6; r <= 7; r++) display.drawCircle(cx, cy, r, GxEPD_WHITE);
  display.fillRect(cx - 8, cy - 2, 4, 4, GxEPD_BLACK);  // gaps where the arrows point
  display.fillRect(cx + 5, cy - 2, 4, 4, GxEPD_BLACK);
  display.fillTriangle(cx - 10, cy - 2, cx - 3, cy - 2, cx - 6, cy + 2, GxEPD_WHITE);  // left: points down
  display.fillTriangle(cx + 3, cy + 2, cx + 10, cy + 2, cx + 6, cy - 2, GxEPD_WHITE);  // right: points up
}

// Phone-style bar on every screen: title (menus) or signal bars on the left,
// battery percentage + icon on the right.
static void drawStatusBar(const char *title, bool online) {
  display.fillRect(0, 0, 200, BAR_H, GxEPD_BLACK);
  textColor(GxEPD_WHITE);
  if (title) {
    useFont(Font::Bold);
    at(6, 15);
    put(fit(title, 120));
  } else {  // 4 signal bars: filled = calendar in sync, outlined = offline
    for (int i = 0; i < 4; i++) {
      const int h = 4 + i * 3, x = 6 + i * 5, y = 16 - h;
      if (online) display.fillRect(x, y, 3, h, GxEPD_WHITE);
      else display.drawRect(x, y, 3, h, GxEPD_WHITE);
    }
    // Status screens are the last thing drawn before deep sleep, so they carry
    // the sleep mark. (While awake, the green LED is on.)
    if (uiSyncing) {
      drawSyncIcon(40, 10);
    } else {
      useFont(Font::Bold);
      at(32, 15);
      put("zZ");
    }
  }
  useFont(Font::Regular);
  const int pct = shownPct();
  if (pct < 0) {
    at(194 - textWidth("USB"), 15);
    put("USB");
    return;
  }
  display.drawRect(168, 5, 22, 11, GxEPD_WHITE);
  display.fillRect(190, 8, 2, 5, GxEPD_WHITE);
  display.fillRect(170, 7, 18 * pct / 100, 7, GxEPD_WHITE);
  char t[6];
  snprintf(t, sizeof t, "%d%%", pct);
  const int tx = 164 - textWidth(t);
  at(tx, 15);
  put(t);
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
  h = fnv(h, &cfg.lang, 1);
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
  useFont(Font::Small);
  textColor(fg);
  char t[8] = "--:--";
  if (st.lastSyncOk) fmtTime(st.lastSyncOk, t, sizeof t);
  char msg[64] = "";
  if (v.stale) snprintf(msg, sizeof msg, tr(S_OFFLINE_SINCE), t);
  else if (v.lowBatt) snprintf(msg, sizeof msg, "%s", tr(S_LOW_BATT));
  if (msg[0]) {
    at(6, 196);
    put(msg);
  }
}

static void drawFree(const View &v) {
  display.fillScreen(GxEPD_WHITE);
  drawStatusBar(nullptr, !v.stale);
  textColor(GxEPD_BLACK);
  fitFont(tr(S_FREE), Font::Huge, Font::Large, 186);
  at(8, 54);
  put(tr(S_FREE));
  display.fillRect(0, 64, 200, 3, GxEPD_BLACK);

  if (v.next) {
    char a[8], b[8], times[24];
    fmtTime(v.next->s, a, sizeof a);
    fmtTime(v.next->e, b, sizeof b);
    snprintf(times, sizeof times, "%s - %s", a, b);
    const char *day = dayLabel(v.next->s, v.now);
    useFont(Font::Bold);
    at(8, 88);
    put(tr(S_NEXT));
    if (day[0]) {
      put(", ");
      put(day);
    }
    useFont(Font::Large);
    at(8, 114);
    put(times);
    if (cfg.showTitles) {
      useFont(Font::Regular);
      printWrapped(eventTitle(*v.next), 8, 138, 186, 20, (v.stale || v.lowBatt) ? 2 : 3);
    }
  } else {
    useFont(Font::Regular);
    printCentered(tr(S_NO_MEETINGS_1), 118);
    printCentered(tr(S_NO_MEETINGS_2), 140);
  }
  drawFooter(v, GxEPD_BLACK);
}

static void drawBusy(const View &v) {
  display.fillScreen(GxEPD_BLACK);
  drawStatusBar(nullptr, !v.stale);
  display.drawFastHLine(0, BAR_H, 200, GxEPD_WHITE);
  textColor(GxEPD_WHITE);
  useFont(Font::Large);
  at(8, 46);
  put(tr(S_BUSY_1));
  fitFont(tr(S_BUSY_2), Font::Huge, Font::Large, 188);
  at(6, 80);
  put(tr(S_BUSY_2));

  char until[8], line[48];
  fmtTime(v.cur->e, until, sizeof until);
  snprintf(line, sizeof line, tr(S_UNTIL), until);
  useFont(Font::Large);
  at(8, 106);
  put(line);
  display.fillRect(8, 114, 184, 2, GxEPD_WHITE);

  useFont(Font::Regular);
  if (cfg.showTitles) printWrapped(eventTitle(*v.cur), 8, 136, 186, 20, 2);

  if (v.stale || v.lowBatt) {
    drawFooter(v, GxEPD_WHITE);
  } else if (v.next) {
    char t[8], nextLine[128];
    fmtTime(v.next->s, t, sizeof t);
    const char *day = dayLabel(v.next->s, v.now);
    snprintf(nextLine, sizeof nextLine, "%s %s%s%s %s", tr(S_NEXT_SHORT), day, day[0] ? " " : "", t,
             cfg.showTitles ? eventTitle(*v.next) : "");
    useFont(Font::Regular);
    printWrapped(nextLine, 8, 190, 186, 20, 1);
  }
}

static void drawMessage(const char *title, const char *l1, const char *l2) {
  display.fillScreen(GxEPD_WHITE);
  drawStatusBar(nullptr, false);
  textColor(GxEPD_BLACK);
  fitFont(title, Font::Large, Font::Bold, 188);
  printCentered(fit(title, 188).c_str(), 74);
  useFont(Font::Regular);
  if (l1) printWrapped(l1, 8, 110, 186, 20, 2);
  if (l2) printWrapped(l2, 8, 160, 186, 20, 2);
}

static void drawView(const View &v) {
  uiBattPct = v.battPct;
  switch (v.screen) {
    case Screen::Free: drawFree(v); break;
    case Screen::Busy: drawBusy(v); break;
    case Screen::NoData: drawMessage(tr(S_CANT_SYNC), st.lastErr, tr(S_PRESS_BOOT)); break;
    case Screen::Critical: drawMessage(tr(S_CHARGE_ME), tr(S_BATT_EMPTY), tr(S_PRESS_AFTER)); break;
    case Screen::Maintenance: drawMessage(tr(S_USB_MODE), tr(S_AWAKE_FLASH), tr(S_SLEEPS_60)); break;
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
    useFont(Font::Regular);
    for (int i = first; i < min(n, first + VISIBLE_ROWS); i++) {
      const Row &r = rows[i];
      const int y = BAR_H + 2 + (i - first) * ROW_H;
      const bool sel = i == cursor;
      const uint16_t fg = sel ? GxEPD_WHITE : GxEPD_BLACK;
      if (sel) display.fillRect(0, y, 200, ROW_H, GxEPD_BLACK);
      textColor(fg);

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
        at(194 - valueW, y + 16);
        put(v);
        valueW += 6;
      }
      at(x, y + 16);
      put(fit(r.text, 194 - x - valueW));
    }
    // Scroll hints when the list is longer than the screen.
    if (first > 0) display.fillTriangle(194, BAR_H + 3, 190, BAR_H + 7, 198, BAR_H + 7, GxEPD_BLACK);
    if (first + VISIBLE_ROWS < n) display.fillTriangle(194, 198, 190, 194, 198, 194, GxEPD_BLACK);
    if (n == 0) {
      textColor(GxEPD_BLACK);
      printCentered(tr(S_NOTHING_HERE), 110);
    }
  });
}

void drawLines(const char *title, const char *const *lines, int n, bool full) {
  present(full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawStatusBar(title, true);
    textColor(GxEPD_BLACK);
    useFont(Font::Regular);
    for (int i = 0; i < n && i < VISIBLE_ROWS; i++) {
      at(6, BAR_H + 18 + i * ROW_H);
      put(fit(lines[i], 188));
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
    textColor(GxEPD_BLACK);
    useFont(Font::Regular);
    for (int i = 0; i < n; i++) printCentered(lines[i], bottom + 20 + i * 20);
  });
}

// ---------------------------------------------------------------- battery chart
// Phone-style battery history: charge over time, with time on the cable as a black
// strip under the chart. Points come from wakes that happened anyway.
void drawBatteryChart() {
  present(false, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawStatusBar(tr(S_BATTERY), true);
    textColor(GxEPD_BLACK);
    const int n = hist.n;
    const uint32_t now = max<uint32_t>(rtcNow(), n ? hist.p[n - 1].t : 0);
    if (n < 2) {
      useFont(Font::Regular);
      printCentered(tr(S_COLLECTING), 100);
    } else {
      constexpr int X0 = 30, X1 = 194, Y0 = 30, Y1 = 138, STRIP = 144;
      const uint32_t t0 = hist.p[0].t;
      const uint32_t span = max<uint32_t>(now - t0, 3600);
      auto px = [&](uint32_t t) { return X0 + (int)((uint64_t)(t - t0) * (X1 - X0) / span); };
      auto py = [&](int pct) { return Y1 - constrain(pct, 0, 100) * (Y1 - Y0) / 100; };

      useFont(Font::Small);
      for (int p : {0, 50, 100}) {  // dotted grid with labels
        const int y = py(p);
        for (int x = X0; x <= X1; x += 4) display.drawPixel(x, y, GxEPD_BLACK);
        char l[5];
        snprintf(l, sizeof l, "%d", p);
        at(X0 - 4 - textWidth(l), y + 4);
        put(l);
      }
      display.drawFastVLine(X0, Y0, Y1 - Y0 + 1, GxEPD_BLACK);

      for (int i = 0; i < n; i++) {  // cable strip, then the charge line (2 px thick)
        const BattPoint &a = hist.p[i];
        const uint32_t tEnd = i + 1 < n ? hist.p[i + 1].t : now;
        if (a.usb) display.fillRect(px(a.t), STRIP, max(1, px(tEnd) - px(a.t)), 6, GxEPD_BLACK);
        if (i + 1 < n) {
          const BattPoint &b = hist.p[i + 1];
          display.drawLine(px(a.t), py(a.pct), px(b.t), py(b.pct), GxEPD_BLACK);
          display.drawLine(px(a.t), py(a.pct) - 1, px(b.t), py(b.pct) - 1, GxEPD_BLACK);
        }
      }
      display.drawFastHLine(X0, STRIP + 6, X1 - X0 + 1, GxEPD_BLACK);

      char t[8], left[24];
      fmtTime(t0, t, sizeof t);
      snprintf(left, sizeof left, "%s %s", weekday(t0), t);
      at(X0, 166);
      put(left);
      at(X1 - textWidth(tr(S_NOW)), 166);
      put(tr(S_NOW));
      const int lx = 104;  // legend: black box = on the cable
      display.fillRect(lx, 158, 10, 6, GxEPD_BLACK);
      at(lx + 13, 166);
      put(tr(S_ON_CABLE));
    }
    char life[64];
    batteryLife(life, sizeof life, uiBattPct);
    useFont(Font::Regular);
    at(6, 192);
    put(fit(life, 188));
  });
}

// ---------------------------------------------------------------- firmware update
void drawUpdating(const char *version, int pct) {
  epdOn();
  present(pct == 0, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawStatusBar(tr(S_UPDATES), true);
    textColor(GxEPD_BLACK);
    useFont(Font::Bold);
    printCentered(tr(S_UPDATING), 80);
    char v[24];
    snprintf(v, sizeof v, "v%s", version);
    useFont(Font::Regular);
    printCentered(v, 104);
    display.drawRect(20, 124, 160, 16, GxEPD_BLACK);
    display.fillRect(22, 126, 156 * constrain(pct, 0, 100) / 100, 12, GxEPD_BLACK);
    useFont(Font::Small);
    printCentered(tr(S_DONT_UNPLUG), 170);
  });
}
