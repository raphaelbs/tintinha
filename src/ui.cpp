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
#include "menu_icons.h"
#include "qrcodegen.h"

static GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> display(
    GxEPD2_154_D67(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));
int uiBattPct = -1;
bool uiCharging = false;
bool uiSyncing = false;
static bool epdPowered = false;
static bool shownKnown = false;  // display buffer == what the panel shows
static bool dropShown = false;  // remember the strip even if a submenu changes the effect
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
constexpr uint8_t FRAMES_MOTION = 0;   // skip G0 and drive once with G1 A
constexpr uint8_t FRAMES_MENU = 10;    // main phase, ~20 ms per frame
constexpr uint8_t FRAMES_STATIC = 15;  // full stock strength for images that stay up
constexpr int CLEAN_AFTER = 20;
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
  if (frames == FRAMES_MOTION) lut[68] = 0;  // InkBoy single scan: skip G1 B (idle)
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

static void sendMasks() {
  const uint8_t zero[2] = {0, 0};
  fbyte(0x4E, 0); fcmd(0x4F); fdata(zero, 2);
  fcmd(0x26); fdata(maskB, FRAME_BYTES);  // R plane: drive black
  fbyte(0x4E, 0); fcmd(0x4F); fdata(zero, 2);
  fcmd(0x24); fdata(maskW, FRAME_BYTES);  // BW plane: drive white
  factivate(0x0C);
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
  sendMasks();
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
  dropShown = false;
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
  // After 20 menu changes, a full refresh clears accumulated ghosting.
  const bool fast = !full && shownKnown && ++partialCount <= CLEAN_AFTER && fastBuffers();
  if (fast) memcpy(prevFrame, display._buffer, FRAME_BYTES);
  compose(draw);
  if (fast) fastScan(prevFrame, FRAMES_MENU);
  else fullRefresh();
}

// Three bit planes count the outstanding pulses for eight pixels at a time.
// A full transition takes eight scans. If we reverse with p left, we only
// need to undo the 8-p scans already sent. After this scan that leaves 7-p
// (invert all three bits). Restarting at seven biases the moving edges.
static bool motionScan(uint8_t *counts) {
  bool any = false;
  for (int i = 0; i < FRAME_BYTES; i++) {
    const uint8_t target = display._buffer[i];
    const uint8_t changed = target ^ prevFrame[i];
    uint8_t &lo = counts[i], &mid = counts[FRAME_BYTES + i], &hi = counts[2 * FRAME_BYTES + i];
    const uint8_t pending = lo | mid | hi;
    const uint8_t drive = pending | changed;
    const uint8_t borrow = pending & ~lo;
    hi ^= (borrow & ~mid) | changed;
    mid ^= borrow | changed;
    lo ^= drive;
    maskB[i] = drive & ~target;
    maskW[i] = drive & target;
    prevFrame[i] = target;
    any |= drive;
  }
  sendMasks();
  return any;
}

constexpr int MOTION_STEPS = 6;

static void watchMenuKeys(const void *) {
  pollMenuPress();
  delay(1);
}

// One bounded burst per click. Only the carousels can queue the next
// menu press and skip ahead. BOOT feedback must not consume menu input.
static bool animateTransition(const std::function<void(int)> &draw, bool inMenu, int firstPose = 1) {
  if (!shownKnown || partialCount >= CLEAN_AFTER || !fastBuffers()) return false;
  auto *counts = (uint8_t *)calloc(3, FRAME_BYTES);
  if (!counts) return false;
  partialCount++;
  memcpy(prevFrame, display._buffer, FRAME_BYTES);
  if (inMenu) display.epd2.setBusyCallback(watchMenuKeys);
  fastBegin(FRAMES_MOTION);
  for (int pose = firstPose; pose <= MOTION_STEPS; pose++) {
    if (inMenu && pollMenuPress()) pose = MOTION_STEPS;
    draw(pose);
    motionScan(counts);
  }
  // Finish any outstanding drive, then one all-HOLD scan. No idle redraws.
  for (int i = 0; i < 8; i++) {
    if (!motionScan(counts)) break;
  }
  if (inMenu) display.epd2.setBusyCallback(nullptr);
  free(counts);
  return true;
}

// ---------------------------------------------------------------- text
// All text goes through U8g2_for_Adafruit_GFX, which draws UTF-8: Latin-1 fonts for
// English, Portuguese, Spanish, French and German, and WenQuanYi (GB2312) for Chinese.
// A string with characters beyond Latin-1 (say, a Chinese meeting title while the
// badge is in Portuguese) switches to the Chinese font by itself.
enum class Font { Compact, Small, Regular, Bold, Large, Huge };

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
      case Font::Compact:
      case Font::Small: return u8g2_font_wqy12_t_gb2312;
      case Font::Regular:
      case Font::Bold: return u8g2_font_wqy14_t_gb2312;
      default: return u8g2_font_wqy16_t_gb2312;  // Large; Huge is this, doubled
    }
  }
  switch (f) {
    case Font::Compact: return u8g2_font_helvR08_tf;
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
static void drawReminder(const View &v, int right);

// Two arrows chasing each other around a circle, white on the black bar.
static void drawSyncIcon(int cx, int cy, bool vertical = false) {
  for (int r = 6; r <= 7; r++) display.drawCircle(cx, cy, r, GxEPD_WHITE);
  if (vertical) {
    display.fillRect(cx - 2, cy - 8, 4, 4, GxEPD_BLACK);
    display.fillRect(cx - 2, cy + 5, 4, 4, GxEPD_BLACK);
    display.fillTriangle(cx + 2, cy - 9, cx + 2, cy - 3, cx - 2, cy - 6, GxEPD_WHITE);
    display.fillTriangle(cx - 2, cy + 3, cx - 2, cy + 9, cx + 2, cy + 6, GxEPD_WHITE);
    return;
  }
  display.fillRect(cx - 8, cy - 2, 4, 4, GxEPD_BLACK);  // gaps where the arrows point
  display.fillRect(cx + 5, cy - 2, 4, 4, GxEPD_BLACK);
  display.fillTriangle(cx - 10, cy - 2, cx - 3, cy - 2, cx - 6, cy + 2, GxEPD_WHITE);  // left: points down
  display.fillTriangle(cx + 3, cy + 2, cx + 10, cy + 2, cx + 6, cy - 2, GxEPD_WHITE);  // right: points up
}

// Leave the right side for power. The left holds a menu title, a live
// reminder, or the usual sync and sleep indicators.
static void drawStatusBar(const char *title = nullptr, const View *view = nullptr) {
  display.fillRect(0, 0, 200, BAR_H, GxEPD_BLACK);
  textColor(GxEPD_WHITE);
  useFont(Font::Regular);
  const int pct = shownPct();
  const bool icon = pct >= 0 && cfg.batteryDisplay != BatteryDisplay::Percent;
  const bool number = pct >= 0 && cfg.batteryDisplay != BatteryDisplay::Icon;
  char t[12] = "USB";
  if (number) snprintf(t, sizeof t, "%d%%", pct);
  const int tx = icon && !number ? 168 : (icon ? 164 : 194) - textWidth(t);
  const int right = tx - (uiCharging && pct >= 0 ? 11 : 0);
  if (view && view->reminders.start) {
    drawReminder(*view, right - 6);
    textColor(GxEPD_WHITE);
  } else if (title) {
    const int room = right - 10;
    fitFont(title, Font::Bold, Font::Regular, room);
    at(6, 15);
    put(fit(title, room));
  } else if (uiSyncing) {
    drawSyncIcon(12, 10);
    const char *label = tr(S_SYNCING);
    const int room = right - 31;
    fitFont(label, Font::Bold, Font::Small, room);
    if (textWidth(label) > room) useFont(Font::Compact);
    at(26, curFont == Font::Bold ? 15 : 14);
    put(fit(label, room));
  } else {  // 4 signal bars: filled = calendar in sync, outlined = offline
    for (int i = 0; i < 4; i++) {
      const int h = 4 + i * 3, x = 6 + i * 5, y = 16 - h;
      if (view && !view->stale) display.fillRect(x, y, 3, h, GxEPD_WHITE);
      else display.drawRect(x, y, 3, h, GxEPD_WHITE);
    }
    // Status screens are the last thing drawn before deep sleep, so they carry
    // the sleep mark. (While awake, the green LED is on.)
    if (view && view->conditions.known() && cfg.theme != THEME_PET) {
      const auto &c = view->conditions;
      char temp[12];
      snprintf(temp, sizeof temp, "%d°C", (int)c.celsius);
      useFont(Font::Bold);
      at(32, 15);
      put(temp);
      const char *label = tr((Str)(S_WX_CLEAR + (int)c.sky - 1));
      useFont(Font::Compact);
      if (curX + 6 + textWidth(label) < right - 3) {
        at(curX + 6, 14);
        put(label);
      }
    } else {
      useFont(Font::Bold);
      at(32, 15);
      put("zZ");
    }
  }
  if (number || pct < 0) {
    useFont(Font::Regular);
    at(tx, 15);
    put(t);
  }
  if (pct < 0) return;
  if (icon) {
    display.drawRect(168, 5, 22, 11, GxEPD_WHITE);
    display.fillRect(190, 8, 2, 5, GxEPD_WHITE);
    display.fillRect(170, 7, (18 * pct + 50) / 100, 7, GxEPD_WHITE);
  }
  if (uiCharging) {  // lightning bolt
    const int bx = tx - 11;
    display.fillTriangle(bx + 5, 3, bx, 11, bx + 5, 11, GxEPD_WHITE);
    display.fillTriangle(bx + 3, 9, bx + 8, 9, bx + 3, 17, GxEPD_WHITE);
  }
}

static void drawStatusBar(const View &v) { drawStatusBar(nullptr, &v); }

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
  h = fnv(h, &cfg.theme, 1);
  h = fnv(h, &cfg.batteryDisplay, 1);
  h = fnv(h, &cfg.weatherEnabled, 1);  // even the offline fallback has its own props
  h = fnv(h, &v.mood, 1);
  h = fnv(h, &v.period, 1);
  h = fnv(h, &v.conditions.sky, 1);
  h = fnv(h, &v.conditions.celsius, 1);
  h = fnv(h, &v.conditions.daylight, 1);
  if (v.reminders.start) {
    h = fnv(h, &v.reminders.start, sizeof v.reminders.start);
    const uint8_t minutes = cfg.countdown ? v.reminders.minutesLeft(v.now) : 0;
    h = fnv(h, &minutes, 1);
    h = fnv(h, &v.reminders.step, 1);
    h = fnv(h, &cfg.reminders.count, 1);
    h = fnv(h, &st.tz, sizeof st.tz);
  }
  if (v.holiday.name) h = fnv(h, v.holiday.name, strlen(v.holiday.name));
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
  drawStatusBar(v);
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
  drawStatusBar(v);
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
  drawStatusBar();
  textColor(GxEPD_BLACK);
  fitFont(title, Font::Large, Font::Bold, 188);
  printCentered(fit(title, 188).c_str(), 74);
  useFont(Font::Regular);
  if (l1) printWrapped(l1, 8, 110, 186, 20, 2);
  if (l2) printWrapped(l2, 8, 160, 186, 20, 2);
}

// ---------------------------------------------------------------- Tintinha
// An ink drop with white eyes. Everything is drawn from shapes, so moods and
// costumes combine freely. (cx, cy) = center of the round part of the body.
constexpr uint16_t BLK = GxEPD_BLACK, WHT = GxEPD_WHITE;

static void thick(int x0, int y0, int x1, int y1, uint16_t c) {
  for (int d = -1; d <= 1; d++) {
    display.drawLine(x0 + d, y0, x1 + d, y1, c);
    display.drawLine(x0, y0 + d, x1, y1 + d, c);
  }
}

static void halfDisc(int cx, int cy, int r, uint16_t c) {  // top half
  for (int dy = 0; dy <= r; dy++) {
    const int dx = (int)sqrtf((float)(r * r - dy * dy));
    display.drawFastHLine(cx - dx, cy - dy, 2 * dx + 1, c);
  }
}

static void dither(int x, int y, int w, int h) {  // "colored" area: 50% gray
  for (int j = 0; j < h; j++)
    for (int i = (j & 1); i < w; i += 2) display.drawPixel(x + i, y + j, BLK);
}

static void sparkle(int x, int y) {
  display.drawFastHLine(x - 4, y, 9, BLK);
  display.drawFastVLine(x, y - 4, 9, BLK);
  display.drawPixel(x - 2, y - 2, BLK), display.drawPixel(x + 2, y + 2, BLK);
  display.drawPixel(x - 2, y + 2, BLK), display.drawPixel(x + 2, y - 2, BLK);
}

static void confetti(int cx, int cy) {
  static const int8_t P[][2] = {{-58, -50}, {-46, -66}, {50, -58}, {60, -36}, {-62, -20}, {56, -10}, {-36, -78}, {38, -76}};
  for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) {
    const int x = cx + P[i][0], y = cy + P[i][1];
    if (i & 1) display.fillRect(x, y, 4, 4, BLK);
    else display.drawLine(x, y, x + 4, y + 3, BLK), display.drawLine(x + 1, y, x + 5, y + 3, BLK);
  }
}

static void drawFlag(int x, int y) {  // 30 x 20, of the holiday's country
  display.fillRect(x, y, 30, 20, WHT);
  switch (cfg.lang) {
    case LANG_EN:  // stripes and a canton
      for (int i = 0; i < 20; i += 4) display.fillRect(x, y + i, 30, 2, BLK);
      display.fillRect(x, y, 13, 10, BLK);
      for (int i = 0; i < 3; i++) display.drawPixel(x + 3 + 4 * i, y + 3, WHT), display.drawPixel(x + 3 + 4 * i, y + 7, WHT);
      break;
    case LANG_FR: display.fillRect(x, y, 10, 20, BLK), dither(x + 20, y, 10, 20); break;
    case LANG_DE: display.fillRect(x, y, 30, 7, BLK), dither(x, y + 7, 30, 6); break;
    case LANG_ES: dither(x, y, 30, 5), dither(x, y + 15, 30, 5); break;
    case LANG_ZH:
      dither(x, y, 30, 20);
      display.fillCircle(x + 7, y + 6, 4, WHT);
      break;
    default:  // Brazil: diamond and globe
      display.drawLine(x + 2, y + 10, x + 15, y + 2, BLK), display.drawLine(x + 15, y + 2, x + 28, y + 10, BLK);
      display.drawLine(x + 28, y + 10, x + 15, y + 18, BLK), display.drawLine(x + 15, y + 18, x + 2, y + 10, BLK);
      display.fillCircle(x + 15, y + 10, 5, BLK);
      display.drawLine(x + 10, y + 9, x + 20, y + 11, WHT);
  }
  display.drawRect(x, y, 30, 20, BLK);
}

static void drawCostume(Costume c, int cx, int cy) {
  const int ey = cy - 2;
  switch (c) {
    case C_NONE: break;
    case C_PARTY:
      display.fillTriangle(cx, cy - 82, cx - 13, cy - 50, cx + 13, cy - 50, WHT);
      display.drawTriangle(cx, cy - 82, cx - 13, cy - 50, cx + 13, cy - 50, BLK);
      display.drawLine(cx - 7, cy - 60, cx + 5, cy - 66, BLK), display.drawLine(cx - 10, cy - 52, cx + 10, cy - 58, BLK);
      display.fillCircle(cx, cy - 83, 3, BLK);
      confetti(cx, cy);
      break;
    case C_XMAS:
      display.fillTriangle(cx - 15, cy - 50, cx + 15, cy - 50, cx + 26, cy - 78, BLK);
      display.fillRoundRect(cx - 18, cy - 55, 36, 9, 4, WHT), display.drawRoundRect(cx - 18, cy - 55, 36, 9, 4, BLK);
      display.fillCircle(cx + 26, cy - 79, 4, WHT), display.drawCircle(cx + 26, cy - 79, 4, BLK);
      break;
    case C_MASK:
      display.fillRoundRect(cx - 24, ey - 8, 48, 16, 7, WHT);
      for (int ex : {cx - 12, cx + 12}) display.fillCircle(ex, ey, 4, BLK), display.drawPixel(ex + 1, ey - 1, WHT);
      thick(cx + 22, ey - 6, cx + 32, ey - 30, BLK);
      display.fillCircle(cx + 33, ey - 34, 5, BLK);
      confetti(cx, cy);
      break;
    case C_BUNNY:
      for (int dx : {-13, 13}) {
        display.fillRoundRect(cx + dx - 6, cy - 82, 12, 36, 6, WHT);
        display.drawRoundRect(cx + dx - 6, cy - 82, 12, 36, 6, BLK);
        display.fillRoundRect(cx + dx - 2, cy - 76, 4, 24, 2, BLK);
      }
      break;
    case C_FLAG:
      thick(cx + 44, cy + 20, cx + 44, cy - 52, BLK);
      drawFlag(cx + 46, cy - 52);
      break;
    case C_HARDHAT:
      halfDisc(cx, cy - 48, 17, WHT);
      display.drawCircleHelper(cx, cy - 48, 17, 1 | 2, BLK);
      display.fillRect(cx - 23, cy - 49, 46, 5, WHT), display.drawRect(cx - 23, cy - 49, 46, 5, BLK);
      display.drawFastVLine(cx, cy - 64, 15, BLK);
      break;
    case C_BALLOON:
    case C_LANTERN:
      display.drawLine(cx + 40, cy + 18, cx + 52, cy - 30, BLK);
      if (c == C_BALLOON) {
        display.fillCircle(cx + 54, cy - 44, 13, WHT);
        display.drawCircle(cx + 54, cy - 44, 13, BLK), display.drawCircle(cx + 54, cy - 44, 12, BLK);
        display.drawCircleHelper(cx + 54, cy - 44, 8, 1, BLK);
        display.fillTriangle(cx + 52, cy - 30, cx + 56, cy - 30, cx + 54, cy - 32, BLK);
      } else {  // red paper lantern
        display.fillRoundRect(cx + 40, cy - 54, 28, 22, 9, BLK);
        for (int x = cx + 46; x <= cx + 62; x += 5) display.drawFastVLine(x, cy - 52, 18, WHT);
        display.fillRect(cx + 47, cy - 58, 14, 4, BLK), display.fillRect(cx + 47, cy - 32, 14, 3, BLK);
        display.drawFastVLine(cx + 54, cy - 29, 6, BLK);
      }
      break;
    case C_FLOWER: {
      const int fx = cx + 16, fy = cy - 40;
      static const int8_t PET[][2] = {{0, -6}, {6, -2}, {4, 5}, {-4, 5}, {-6, -2}};
      for (auto &q : PET) display.fillCircle(fx + q[0], fy + q[1], 4, WHT), display.drawCircle(fx + q[0], fy + q[1], 4, BLK);
      display.fillCircle(fx, fy, 3, BLK);
      break;
    }
    case C_SUNGLASSES:
      for (int ex : {cx - 12, cx + 12}) {
        display.fillRoundRect(ex - 9, ey - 6, 18, 12, 4, WHT);
        display.fillRoundRect(ex - 7, ey - 4, 14, 8, 3, BLK);
        display.drawPixel(ex - 4, ey - 2, WHT);
      }
      display.drawFastHLine(cx - 3, ey - 3, 7, WHT);
      break;
    case C_CROWN:
      display.fillRect(cx - 16, cy - 58, 32, 10, WHT);
      display.fillTriangle(cx - 16, cy - 58, cx - 16, cy - 72, cx - 6, cy - 58, WHT);
      display.fillTriangle(cx - 8, cy - 58, cx, cy - 76, cx + 8, cy - 58, WHT);
      display.fillTriangle(cx + 6, cy - 58, cx + 16, cy - 72, cx + 16, cy - 58, WHT);
      display.drawLine(cx - 16, cy - 48, cx - 16, cy - 72, BLK), display.drawLine(cx - 16, cy - 72, cx - 7, cy - 60, BLK);
      display.drawLine(cx - 7, cy - 60, cx, cy - 76, BLK), display.drawLine(cx, cy - 76, cx + 7, cy - 60, BLK);
      display.drawLine(cx + 7, cy - 60, cx + 16, cy - 72, BLK), display.drawLine(cx + 16, cy - 72, cx + 16, cy - 48, BLK);
      display.drawFastHLine(cx - 16, cy - 48, 33, BLK);
      for (int dx : {-9, 0, 9}) display.fillCircle(cx + dx, cy - 53, 2, BLK);
      break;
  }
}

#include "weather_art.h"

static void drawPet(Mood m, Costume costume, int cx, int cy, bool scene) {
  // ground shadow
  display.drawFastHLine(cx - 24, cy + 37, 49, BLK);
  for (int x = cx - 32; x <= cx + 32; x += 3) display.drawPixel(x, cy + 39, BLK);
  // arms
  if (m == Mood::Party) {
    thick(cx - 26, cy + 2, cx - 44, cy - 26, BLK), thick(cx + 26, cy + 2, cx + 44, cy - 26, BLK);
    display.fillCircle(cx - 45, cy - 28, 4, BLK), display.fillCircle(cx + 45, cy - 28, 4, BLK);
  } else if (m == Mood::Tired || m == Mood::Sick) {
    thick(cx - 28, cy + 12, cx - 38, cy + 30, BLK), thick(cx + 28, cy + 12, cx + 38, cy + 30, BLK);
  } else {
    thick(cx - 28, cy + 10, cx - 42, cy + 20, BLK), thick(cx + 28, cy + 10, cx + 42, cy + 20, BLK);
  }
  // body: an ink drop
  display.fillCircle(cx, cy, 32, BLK);
  display.fillTriangle(cx, cy - 58, cx - 27, cy - 18, cx + 27, cy - 18, BLK);
  display.fillCircle(cx - 21, cy - 12, 3, WHT);
  display.fillCircle(cx - 15, cy - 22, 1, WHT);

  // eyes
  const int ey = cy - 2;
  for (int ex : {cx - 12, cx + 12}) {
    switch (m) {
      case Mood::Sleep:  // closed, curving down
        display.fillCircle(ex, ey, 5, WHT), display.fillCircle(ex, ey - 2, 5, BLK);
        break;
      case Mood::Happy: case Mood::Party: case Mood::Eating: case Mood::Holiday:  // ^ ^
        display.fillCircle(ex, ey + 1, 5, WHT), display.fillCircle(ex, ey + 4, 5, BLK);
        break;
      case Mood::Focus:
        display.fillRect(ex - 5, ey - 2, 11, 5, WHT);
        display.fillRect(ex - 1, ey - 1, 3, 3, BLK);
        break;
      case Mood::Tired:  // half closed
        display.fillCircle(ex, ey, 5, WHT), display.fillRect(ex - 6, ey - 6, 13, 6, BLK);
        display.fillRect(ex - 1, ey + 1, 3, 2, BLK);
        break;
      case Mood::Sick:  // dizzy
        display.drawCircle(ex, ey, 5, WHT), display.drawCircle(ex, ey, 2, WHT);
        break;
      case Mood::Hungry:  // big pleading eyes
        display.fillCircle(ex, ey, 7, WHT), display.fillCircle(ex + 1, ey + 1, 4, BLK);
        display.fillCircle(ex - 2, ey - 2, 1, WHT);
        break;
      default:
        display.fillCircle(ex, ey, 5, WHT), display.fillCircle(ex + 1, ey + 1, 2, BLK);
    }
  }
  // mouth
  const int my = cy + 12;
  switch (m) {
    case Mood::Happy: case Mood::Party: case Mood::Eating: case Mood::Holiday:
      display.fillCircle(cx, my - 2, 8, WHT), display.fillRect(cx - 9, my - 11, 19, 9, BLK);
      break;
    case Mood::Sleep: display.drawCircle(cx, my + 2, 2, WHT); break;
    case Mood::Focus: display.fillRect(cx - 6, my + 1, 13, 2, WHT); break;
    case Mood::Tired: case Mood::Sick:
      for (int i = 0; i < 4; i++) display.drawLine(cx - 8 + 4 * i, my + 2 + (i & 1) * 3, cx - 4 + 4 * i, my + 2 + !(i & 1) * 3, WHT);
      break;
    case Mood::Hungry: display.fillCircle(cx, my + 2, 6, WHT), display.fillCircle(cx, my + 5, 3, BLK); break;
    default: display.fillCircle(cx, my - 1, 5, WHT), display.fillRect(cx - 6, my - 7, 13, 6, BLK);
  }
  // extras around her
  switch (m) {
    case Mood::Sleep:
      if (scene) break;
      useFont(Font::Bold), textColor(BLK);
      at(cx + 34, cy - 30), put("z");
      useFont(Font::Large), at(cx + 46, cy - 46), put("Z");
      break;
    case Mood::Focus:
    case Mood::Tired:  // headphones
      for (int r = 39; r <= 41; r++) display.drawCircleHelper(cx, cy - 2, r, 1 | 2, BLK);
      display.fillRoundRect(cx - 46, cy - 12, 10, 22, 4, BLK), display.fillRoundRect(cx + 36, cy - 12, 10, 22, 4, BLK);
      if (m == Mood::Tired) {  // sweat drop
        display.drawCircle(cx + 50, cy - 30, 4, BLK);
        display.drawLine(cx + 46, cy - 31, cx + 50, cy - 40, BLK), display.drawLine(cx + 54, cy - 31, cx + 50, cy - 40, BLK);
      }
      break;
    case Mood::Sick:  // bandage on the head
      display.fillRoundRect(cx - 16, cy - 40, 32, 9, 4, WHT);
      for (int x = cx - 8; x <= cx + 8; x += 4) display.drawPixel(x, cy - 36, BLK);
      break;
    case Mood::Hungry: {  // thinking of a battery
      display.fillCircle(cx + 40, cy - 30, 2, BLK), display.fillCircle(cx + 46, cy - 38, 3, BLK);
      display.fillRoundRect(cx + 44, cy - 66, 36, 22, 9, WHT), display.drawRoundRect(cx + 44, cy - 66, 36, 22, 9, BLK);
      display.drawRect(cx + 52, cy - 60, 18, 10, BLK), display.fillRect(cx + 70, cy - 57, 2, 4, BLK);
      display.fillRect(cx + 54, cy - 58, 3, 6, BLK);
      break;
    }
    case Mood::Eating:  // lightning bolt
      display.fillTriangle(cx + 48, cy - 50, cx + 38, cy - 30, cx + 48, cy - 32, BLK);
      display.fillTriangle(cx + 46, cy - 34, cx + 56, cy - 34, cx + 44, cy - 12, BLK);
      break;
    case Mood::Party: confetti(cx, cy); break;
    case Mood::Happy:
      if (!scene) { sparkle(cx + 46, cy - 40); sparkle(cx - 50, cy - 30); }
      break;
    default: break;
  }
  drawCostume(costume, cx, cy);
}

static void speechBubble(const char *text, int tipX, int tipY) {
  useFont(Font::Small);
  const int w = min<int>(textWidth(text) + 12, 96), h = 20, x = 4, y = BAR_H + 6;
  display.fillRoundRect(x, y, w, h, 7, WHT);
  display.drawRoundRect(x, y, w, h, 7, BLK);
  display.fillTriangle(x + w - 22, y + h - 1, x + w - 12, y + h - 1, tipX, tipY, WHT);
  display.drawLine(x + w - 22, y + h - 1, tipX, tipY, BLK);
  display.drawLine(x + w - 12, y + h - 1, tipX, tipY, BLK);
  textColor(BLK);
  at(x + 6, y + 14);
  put(fit(text, w - 10));
}

static void drawPetView(const View &v) {
  display.fillScreen(WHT);
  drawStatusBar(v);
  const int cx = 112, cy = 102;
  // Keep headphones, battery and network warnings, holidays and Friday
  // celebrations recognizable. They still get the temperature beside them.
  const bool scene = cfg.weatherEnabled &&
      (v.mood == Mood::Normal || v.mood == Mood::Happy || v.mood == Mood::Sleep);
  if (scene) weatherArt::sky(v.period, v.conditions.sky);
  drawPet(v.mood, v.holiday.costume, cx, cy, scene);
  if (scene) weatherArt::dress(v, cx, cy);
  if (v.conditions.known()) weatherArt::reading(v.conditions);
  const Str message = scene && v.mood != Mood::Sleep ? (Str)(S_MORNING + (int)v.period)
                                                     : (Str)(S_MOOD_NORMAL + (int)v.mood);
  speechBubble(tr(message), cx - 38, cy - 36);

  // status below her
  textColor(BLK);
  char l1[48], l2[96] = "";
  const char *l3 = "";
  if (v.cur) {
    snprintf(l1, sizeof l1, langIsCjk() ? "%s%s" : "%s %s", tr(S_BUSY_1), tr(S_BUSY_2));
    char until[8];
    fmtTime(v.cur->e, until, sizeof until);
    snprintf(l2, sizeof l2, tr(S_UNTIL), until);
    if (cfg.showTitles) l3 = eventTitle(*v.cur);
  } else {
    snprintf(l1, sizeof l1, "%s", tr(S_FREE));
    if (v.holiday.name) {
      snprintf(l2, sizeof l2, "%s", v.holiday.name);
    } else if (v.next) {
      char t[8];
      fmtTime(v.next->s, t, sizeof t);
      const char *day = dayLabel(v.next->s, v.now);
      snprintf(l2, sizeof l2, "%s: %s%s%s", tr(S_NEXT_SHORT), day, day[0] ? " " : "", t);
      if (cfg.showTitles) l3 = eventTitle(*v.next);
    } else {
      snprintf(l2, sizeof l2, "%s", tr(S_NO_MEETINGS_1));
    }
  }
  // l1 big on the left, l2 next to it or below
  fitFont(l1, Font::Large, Font::Bold, 188);
  at(6, 166);
  put(fit(l1, 188));
  useFont(Font::Regular);
  at(6, 184);
  put(fit(l2, 188));
  if (v.stale || v.lowBatt) {
    drawFooter(v, BLK);
  } else if (l3[0]) {
    useFont(Font::Small);
    at(6, 198);
    put(fit(l3, 188));
  }
}

// ---------------------------------------------------------------- door sign
static void printBigCentered(const char *s, int y, int maxW) {
  fitFont(s, Font::Huge, Font::Bold, maxW);
  printCentered(fit(s, maxW).c_str(), y);
}

static void drawDoorView(const View &v) {
  const bool busy = v.cur != nullptr;
  const uint16_t bg = busy ? BLK : WHT, fg = busy ? WHT : BLK;
  display.fillScreen(bg);
  drawStatusBar(v);
  display.drawRect(4, BAR_H + 4, 192, 200 - BAR_H - 8, fg);
  display.drawRect(7, BAR_H + 7, 186, 200 - BAR_H - 14, fg);
  textColor(fg);
  if (busy) {
    printBigCentered(tr(S_DOOR_BUSY), 90, 176);
    char until[8], line[32];
    fmtTime(v.cur->e, until, sizeof until);
    snprintf(line, sizeof line, tr(S_UNTIL), until);
    useFont(Font::Large);
    printCentered(line, 128);
    useFont(Font::Regular);
    printCentered(tr(S_DOOR_DND), 164);
  } else {
    const char *a = tr(S_DOOR_IN_1), *b = tr(S_DOOR_IN_2);
    if (b[0]) {
      printBigCentered(a, 84, 176);
      printBigCentered(b, 126, 176);
    } else {
      printBigCentered(a, 108, 176);
    }
    if (v.next) {
      char t[8], line[48];
      fmtTime(v.next->s, t, sizeof t);
      const char *day = dayLabel(v.next->s, v.now);
      snprintf(line, sizeof line, "%s: %s%s%s", tr(S_NEXT_SHORT), day, day[0] ? " " : "", t);
      useFont(Font::Regular);
      printCentered(line, 166);
    }
  }
  if (v.stale || v.lowBatt) drawFooter(v, fg);
}

// Use the signal and sleep area while a reminder is active. Keep the
// absolute start time visible, even during a sync or another meeting.
static void drawReminder(const View &v, int right) {
  const ReminderPlan &r = v.reminders;
  if (uiSyncing) {
    drawSyncIcon(12, 10);
  } else {
    display.fillCircle(11, 8, 6, WHT);
    display.fillRect(5, 8, 13, 6, WHT);
    if (r.step < cfg.reminders.count) {
      display.fillCircle(11, 8, 4, BLK);
      display.fillRect(7, 8, 9, 5, BLK);
    }
    display.fillRect(3, 13, 17, 2, WHT);
    display.fillCircle(11, 16, 2, WHT);
    display.fillRect(10, 1, 3, 2, WHT);
  }

  char time[8], label[24];
  fmtTime(r.start, time, sizeof time);
  if (cfg.countdown) snprintf(label, sizeof label, tr(S_MINUTES), (int)r.minutesLeft(v.now));
  else snprintf(label, sizeof label, "%d/%d", r.step, cfg.reminders.count);

  const Font clock = right < 120 ? Font::Small : Font::Bold;
  useFont(clock);
  const int padding = clock == Font::Small ? 3 : 5;
  const int width = textWidth(time) + 2 * padding;
  const int x = right - width;
  display.fillRoundRect(x, 1, width, BAR_H - 2, 4, WHT);
  textColor(BLK);
  at(x + padding, clock == Font::Small ? 14 : 15);
  put(time);

  const int room = x - 26;
  fitFont(label, Font::Bold, Font::Small, room);
  if (textWidth(label) > room) useFont(Font::Compact);
  textColor(WHT);
  at(23 + (room - (int)textWidth(label)) / 2, curFont == Font::Bold ? 15 : 14);
  put(label);
}

static void drawEndPrompt(const View &prompt) {
  const Event &meeting = *prompt.cur;
  display.fillScreen(WHT);
  drawStatusBar(tr(S_MEETINGS));
  textColor(BLK);
  const char *question = tr(S_MEETING_OVER);
  fitFont(question, Font::Large, Font::Bold, 188);
  printCentered(fit(question, 188).c_str(), 54);

  char from[8], to[8], hours[20];
  fmtTime(meeting.s, from, sizeof from);
  fmtTime(meeting.e, to, sizeof to);
  snprintf(hours, sizeof hours, "%s - %s", from, to);
  const bool showTitle = cfg.showTitles && cfg.theme != THEME_DOOR;
  useFont(Font::Regular);
  printCentered(hours, showTitle ? 80 : 90);
  if (showTitle) printCentered(fit(eventTitle(meeting), 188).c_str(), 102);
  display.drawFastHLine(8, 115, 184, BLK);

  for (int i = 0; i < 2; i++) {
    const int y = 123 + 35 * i;
    const bool selected = prompt.endChoice == i;
    const uint16_t ink = selected ? WHT : BLK;
    if (selected) display.fillRoundRect(8, y, 184, 32, 6, BLK);
    for (int d = -1; d <= 1; ++d) {
      if (i == 0) {
        display.drawLine(19, y + 16 + d, 24, y + 21 + d, ink);
        display.drawLine(24, y + 21 + d, 34, y + 11 + d, ink);
      } else {
        display.drawLine(21, y + 11 + d, 32, y + 22 + d, ink);
        display.drawLine(21, y + 22 + d, 32, y + 11 + d, ink);
      }
    }
    useFont(selected ? Font::Bold : Font::Regular);
    textColor(ink);
    at(46, y + 22);
    put(tr(i ? S_CANCEL : S_OK));
  }
}

static void drawView(const View &v) {
  uiBattPct = v.battPct;
  switch (v.screen) {
    case Screen::Free:
    case Screen::Busy:
      if (cfg.theme == THEME_PET) drawPetView(v);
      else if (cfg.theme == THEME_DOOR) drawDoorView(v);
      else if (v.screen == Screen::Free) drawFree(v);
      else drawBusy(v);
      break;
    case Screen::ConfirmEnd: drawEndPrompt(v); break;
    case Screen::NoData: drawMessage(tr(S_CANT_SYNC), st.lastErr, tr(S_PRESS_BOOT)); break;
    case Screen::Critical: drawMessage(tr(S_CHARGE_ME), tr(S_BATT_EMPTY), tr(S_PRESS_AFTER)); break;
    case Screen::Maintenance: drawMessage(tr(S_USB_MODE), tr(S_AWAKE_FLASH), tr(S_SLEEPS_60)); break;
  }
}

void render(const View &v) {
  epdOn();
  if (v.screen == Screen::ConfirmEnd) display.epd2.setBusyCallback(watchMenuKeys);
  present(true, [&] { drawView(v); });
  display.epd2.setBusyCallback(nullptr);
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
  // Preserve a second tap even if it ends while the panel is still busy.
  const bool prompt = to.screen == Screen::ConfirmEnd;
  if (prompt) display.epd2.setBusyCallback(watchMenuKeys);
  fastScan(prevFrame, prompt && from.screen == Screen::ConfirmEnd ? FRAMES_MENU : FRAMES_STATIC);
  display.epd2.setBusyCallback(nullptr);
  shownKnown = true;
  epdOff();
}

// The BOOT tap gets a single drop, a splash and a quarter turn. The last
// pose is the ordinary syncing mark so renderSwap can remove it exactly.
static void syncPose(int pose) {
  display.fillRect(0, 0, 23, BAR_H, BLK);
  if (pose <= 3) {
    const int y = 4 + pose * 3, r = 3 + pose;
    display.fillTriangle(12, y - r - 3, 12 - r + 1, y - 2, 12 + r - 1, y - 2, WHT);
    display.fillCircle(12, y, r, WHT);
    display.fillCircle(10, y - 1, 1, BLK);
  } else if (pose == 4) {
    display.fillRoundRect(4, 11, 17, 7, 3, WHT);
    for (int sign : {-1, 1}) {
      display.fillCircle(12 + sign * 8, 7, 2, WHT);
      display.fillCircle(12 + sign * 5, 3, 1, WHT);
    }
  } else drawSyncIcon(12, 10, pose == 5);
}

void renderSyncStart(const View *from, const View &v) {
  epdOn();
  if (from) {
    compose([&] { drawView(*from); });
    shownKnown = true;
  }
  uiSyncing = true;
  auto draw = [&](int pose) {
    if (pose == 1) drawView(v);
    syncPose(pose);
  };
  if (!fastBuffers()) {
    present(true, [&] { drawView(v); });
  } else {
    // A changed battery or a cache miss can require a full redraw. Show
    // the first pose right away, then move only the icon in the bar.
    if (!from) present(true, [&] { draw(1); });
    if (cfg.menuEffect == MenuEffect::None || !animateTransition(draw, false, from ? 1 : 2)) {
      // Keep rapid scans opt-in. Two standard partials still show feedback.
      if (from) present(false, [&] { draw(1); });
      present(false, [&] { draw(MOTION_STEPS); });
    }
  }
  uiSyncing = false;
  epdOff();
}

// ---------------------------------------------------------------- menu screens
constexpr int ROW_H = 22, VISIBLE_ROWS = 8;

// A falling drop stretches, spreads on contact, then rounds out. The
// intermediate silhouettes stay between the status bar and the label.
static void inkDrop(Str label, int pose) {
  struct Drop { int y, radius, tip; };
  static constexpr Drop path[] = {
    {38, 16, 21}, {44, 19, 21}, {55, 24, 22}, {71, 33, 24}, {87, 30, 44}, {80, 37, 24}
  };
  static_assert(sizeof path / sizeof path[0] == MOTION_STEPS);
  const auto &d = path[pose - 1];
  const int dy = d.radius * d.radius / (d.y - d.tip);
  const int dx = (int)roundf(sqrtf(d.radius * d.radius - dy * dy));
  display.fillTriangle(100, d.tip, 100 - dx, d.y - dy, 100 + dx, d.y - dy, BLK);
  if (pose == 5) display.fillRoundRect(57, 57, 87, 61, 30, BLK);
  else display.fillCircle(100, d.y, d.radius, BLK);
  if (pose >= 5) {
    for (int sign : {-1, 1}) {
      const int x = 100 + sign * (pose == 5 ? 52 : 43);
      display.fillCircle(x, pose == 5 ? 97 : 105, 3, BLK);
      display.fillCircle(x + 6 * sign, pose == 5 ? 91 : 99, 1, BLK);
    }
    const int w = pose == 5 ? 38 : 24;
    display.drawFastHLine(100 - w, 120, 2 * w + 1, BLK);
  }
  if (pose == MOTION_STEPS) {
    display.fillCircle(94, 44, 3, WHT);
    display.fillCircle(99, 37, 1, WHT);
  }
  MenuIcon(display, 100, d.y + (pose == MOTION_STEPS ? 3 : 0), pose <= 3 ? 1 : 2, WHT, BLK).draw(label);
}

// Both projections reuse the same 800 bytes of scratch space.
static GFXcanvas1 &menuTile() {
  static GFXcanvas1 tile(80, 80);
  return tile;
}

// Project one rotating face onto the panel. The center moves along an
// arc. Inverse-map columns so the narrow, receding edges have no holes.
static void rotatingTile(Str label, float position) {
  auto &tile = menuTile();
  const float angle = position * 0.78f, s = sinf(angle), c = cosf(angle);
  const float zoom = 1.0f / (1.0f + 1.7f * (1.0f - c));
  const float center = 100 + 107 * s;
  const int cy = 73 - (int)roundf(16 * (1 - zoom));
  const bool active = fabsf(position) < 0.5f;
  if (!tile.getBuffer()) {
    MenuIcon(display, (int)center, cy, active ? 2 : 1, BLK, WHT).draw(label);
    return;
  }
  tile.fillScreen(0);
  tile.fillRoundRect(0, 0, 80, 80, 20, 1);
  if (!active) tile.fillRoundRect(4, 4, 72, 72, 16, 0);
  MenuIcon(tile, 40, 40, 2, active ? 0 : 1, active ? 1 : 0).draw(label);
  // Perspective division for a plane turned around the vertical axis.
  const float slope = s / 150.0f;
  for (int x = max(0, (int)center - 50); x < min(200, (int)center + 50); x++) {
    const float screenX = x + 0.5f - center;
    const float divisor = zoom * c - screenX * slope;
    if (divisor <= 0) continue;
    const float u = screenX / divisor;
    if (u < -40 || u >= 40) continue;
    const float scale = zoom / (1 + u * slope);
    const int height = (int)ceilf(40 * scale);
    const float inv = 1 / scale;
    for (int y = -height; y < height; y++) {
      const int v = (int)(40 + (y + 0.5f) * inv);
      if (tile.getPixel((int)(40 + u), v)) display.drawPixel(x, cy + y, BLK);
    }
  }
}

// Tilt each tile about a horizontal axis. As it comes into focus it
// becomes a drop, spreading briefly on contact before springing back.
static void dropTile(Str label, float angle, int cy, bool focus, bool splash) {
  constexpr int cx = 45;
  auto &tile = menuTile();
  if (!tile.getBuffer()) {
    if (cy >= BAR_H + 14 && cy <= 167)
      MenuIcon(display, cx, cy, focus ? 2 : 1, BLK, WHT).draw(label);
    return;
  }
  tile.fillScreen(0);
  if (focus) {
    tile.fillTriangle(40, 0, 16, 23, 64, 23, 1);
    tile.fillCircle(40, 46, 33, 1);
    tile.fillCircle(34, 16, 2, 0);
    tile.fillCircle(38, 11, 1, 0);
    MenuIcon(tile, 40, 47, 2, 0, 1).draw(label);
  } else {
    tile.fillRoundRect(0, 0, 80, 80, 20, 1);
    tile.fillRoundRect(4, 4, 72, 72, 16, 0);
    MenuIcon(tile, 40, 40, 2, 1, 0).draw(label);
  }
  const float c = cosf(angle), slope = sinf(angle) / 150.0f;
  const float zoom = 1.0f / (1.0f + 2.1f * (1.0f - c));
  const float width = splash ? 1.12f : zoom;
  const float height = splash ? 0.78f : zoom;
  if (splash) cy += 8;
  for (int y = max(BAR_H, cy - 44); y < min(181, cy + 44); y++) {
    const float dy = y + 0.5f - cy;
    const float divisor = height * c - dy * slope;
    if (divisor <= 0) continue;
    const float v = dy / divisor;
    if (v < -40 || v >= 40) continue;
    const float inv = (1 + v * slope) / width;
    const int half = (int)ceilf(40 / inv);
    for (int x = -half; x < half; x++) {
      const float u = 40 + (x + 0.5f) * inv;
      if (u >= 0 && u < 80 && tile.getPixel((int)u, (int)(40 + v)))
        display.drawPixel(cx + x, y, BLK);
    }
  }
  if (focus && angle == 0) {
    for (int sign : {-1, 1}) {
      display.fillCircle(cx + sign * (splash ? 38 : 30), splash ? 129 : 134, splash ? 3 : 2, BLK);
      display.fillCircle(cx + sign * (splash ? 38 : 35), splash ? 120 : 130, 1, BLK);
    }
    const int w = splash ? 34 : 21;
    display.drawFastHLine(cx - w, 143, 2 * w + 1, BLK);
  }
}

static void dropCaption(const MenuItem &item, int cy, bool focus) {
  constexpr int x = 87, room = 196 - x;
  const char *name = tr(item.label);
  textColor(BLK);
  if (!focus) {
    fitFont(name, Font::Small, Font::Compact, room);
    at(x, cy + 5);
    put(fit(name, room));
    return;
  }
  const bool hasValue = item.value && item.value[0];
  fitFont(name, Font::Large, Font::Bold, room);
  const bool wrap = textWidth(name) > room && strchr(name, ' ');
  if (wrap) {
    printWrapped(name, x, cy - (hasValue ? 14 : 3), room, 20, 2);
  } else {
    if (textWidth(name) > room) fitFont(name, Font::Small, Font::Compact, room);
    at(x, cy + (curFont == Font::Large ? 9 : 6) - (hasValue ? 10 : 0));
    put(fit(name, room));
  }
  if (hasValue) {
    useFont(Font::Small);
    at(x, cy + (wrap ? 26 : 19));
    put(fit(item.value, room));
  }
}

static void verticalCarousel(const MenuItem *items, int n, int cursor, int step, int pose) {
  // A short press brings the next item down from above. A long press
  // runs uphill, without the impact frame.
  static constexpr float down[MOTION_STEPS] = {.08f, .24f, .50f, .76f, 1.f, 1.f};
  static constexpr float up[MOTION_STEPS] = {.08f, .25f, .50f, .75f, .92f, 1.f};
  const float progress = (step < 0 ? up : down)[pose - 1];
  for (int i = -2; i <= 2; ++i) {
    const float pos = step * (progress - 1) - i;
    const float distance = fabsf(pos);
    if (distance > 1.65f) continue;
    const MenuItem &item = items[(cursor + n + i) % n];
    const float angle = pos * 0.91f;
    const int cy = 101 + (int)roundf(73 * sinf(angle) + 4.5f * pos);
    const bool focus = distance < 0.5f || (distance == 0.5f && i == 0);
    dropTile(item.label, angle, cy, focus, step > 0 && i == 0 && pose == MOTION_STEPS - 1);
    if (distance <= 1.16f) dropCaption(item, cy, focus);
  }
}

static void carouselArt(const MenuItem *items, int n, int cursor, int step, int pose) {
  if (cfg.menuEffect == MenuEffect::Spin) {
    const float t = (float)pose / MOTION_STEPS;
    const float shift = step * (1 - t * t * (3 - 2 * t));
    for (int i = -2; i <= 2; i++) {
      const float position = i + shift;
      if (fabsf(position) < 1.9f) rotatingTile(items[(cursor + n + i) % n].label, position);
    }
    return;
  }
  for (int d : {-1, 1}) {
    MenuIcon(display, 100 + d * 79, 73, 1, BLK, WHT).draw(items[(cursor + n + d) % n].label);
    const int x = 100 + d * 54;
    display.drawLine(x, 68, x + d * 5, 73, BLK);
    display.drawLine(x, 78, x + d * 5, 73, BLK);
  }
  if (cfg.menuEffect == MenuEffect::Ink) inkDrop(items[cursor].label, pose);
  else {
    display.fillRoundRect(59, 32, 82, 82, 22, BLK);
    MenuIcon(display, 100, 73, 2, WHT, BLK).draw(items[cursor].label);
  }
}

static void horizontalCarousel(const MenuItem *items, int n, int cursor, int step, int pose) {
  carouselArt(items, n, cursor, step, pose);
  const MenuItem &item = items[cursor];
  const char *name = tr(item.label);
  const bool hasValue = item.value && item.value[0];
  textColor(BLK);
  fitFont(name, Font::Large, Font::Bold, 190);
  if (textWidth(name) > 190) useFont(Font::Regular);
  printCentered(fit(name, 190).c_str(), hasValue ? 146 : 152);
  if (hasValue) {
    useFont(Font::Regular);
    printCentered(fit(item.value, 188).c_str(), 168);
  }
}

// The ASCII version stays tiny even when the UI uses a CJK font.
static void menuVersion() {
  const String tag = String("v") + fwVersion();
  u8g.setFont(u8g2_font_micro_tr);
  u8g.setFontMode(1);
  u8g.setForegroundColor(BLK);
  u8g.drawUTF8(195 - u8g.getUTF8Width(tag.c_str()), 196, tag.c_str());
}

void drawCarousel(Str title, const MenuItem *items, int n, int cursor, bool full, int step) {
  if (cfg.menuEffect == MenuEffect::Drop3D) dropShown = true;
  auto draw = [&](int pose) {
    display.fillScreen(WHT);
    drawStatusBar(tr(title));
    if (cfg.menuEffect == MenuEffect::Drop3D) verticalCarousel(items, n, cursor, step, pose);
    else horizontalCarousel(items, n, cursor, step, pose);
    for (int i = 0; i < n; i++) {
      const int x = 100 + 15 * i - (n - 1) * 15 / 2;
      if (i == cursor) display.fillRoundRect(x - 6, 182, 13, 7, 3, BLK);
      else display.drawCircle(x, 185, 2, BLK);
    }
    menuVersion();
  };
  if (step && !full && cfg.menuEffect != MenuEffect::None && animateTransition(draw, true)) return;
  present(full, [&] { draw(MOTION_STEPS); });
}

void closeMenuDisplay() {
  // A normal full refresh alone can leave the rim of the moving drop.
  // Sweep its column once, like moving a list selection across those rows.
  // The regular full status refresh follows, even after a menu timeout.
  if (dropShown && shownKnown && fastBuffers()) {
    for (uint16_t color : {BLK, WHT}) {
      memcpy(prevFrame, display._buffer, FRAME_BYTES);
      display.fillRect(0, BAR_H, 87, 181 - BAR_H, color);
      fastScan(prevFrame, FRAMES_MENU);
    }
  }
  epdOff();
}

void drawList(const char *title, const Row *rows, int n, int cursor, bool full) {
  present(full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawStatusBar(title);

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
        const String v = fit(r.value, max(80, 194 - x - 6 - (int)textWidth(r.text)));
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
    drawStatusBar(title);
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
    drawStatusBar(title);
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
    drawStatusBar(tr(S_BATTERY));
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
    drawStatusBar(tr(S_UPDATES));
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
