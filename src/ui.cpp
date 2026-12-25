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
#include "quintal.h"
#include "timeline.h"
#include "qrcodegen.h"

static GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> display(
    GxEPD2_154_D67(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));
int uiBattPct = -1;
bool uiCharging = false;
bool uiSyncing = false;
bool uiTapped = false;
static bool epdPowered = false;
bool uiKnown = false;
static int partialCount = 0;
static bool syncKeys = false;  // the button labels of a tapped sync are up
static bool menuKeysUp = false;  // the button labels are over a menu screen, see keys.h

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
constexpr uint8_t FRAMES_STATIC = 15;  // full stock strength, everything but the carousel's steps
constexpr int CLEAN_AFTER = 20;
static bool fastOn = false;
static uint8_t fastFrames = 0;
static uint8_t *prevFrame = nullptr, *maskB = nullptr, *maskW = nullptr;
static size_t shownScreen = 0;  // which menu screen is up, 0 = none yet
static bool carouselMoved = false;  // its last step may have left traces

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

// A video of a badge showed that the first power-up after a full refresh takes
// 30% (left) to 60% (right) of the ink from every black pixel nobody drives.
// It happens once. After that black stays black, also through later power-ups.
// So the first update must drive the pixels that stay black as well.
static void seatInk(const uint8_t *from, const uint8_t *to) {
  for (int i = 0; i < FRAME_BYTES; i++) maskB[i] |= ~from[i] & ~to[i];
  st.looseInk = false;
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
  if (st.looseInk) seatInk(from, to);
  fastBegin(frames);
  sendMasks();
}

// ---------------------------------------------------------------- panel power
void epdOn() {
  if (epdPowered) return;
  digitalWrite(PIN_EPD_PWR, LOW);
  delay(10);
  SPI.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);
  // GxEPD2 would blank the panel before the first full refresh. A full refresh
  // drives every pixel anyway, so that only doubles the wait.
  display.init(0, false, 10, false);
  display.setRotation(0);
  epdPowered = true;
  shownScreen = 0;
  carouselMoved = false;
  partialCount = 0;
}

void epdOff() {
  if (!epdPowered) return;
  fastEnd();
  display.hibernate();
  SPI.end();
  digitalWrite(PIN_EPD_PWR, HIGH);
  epdPowered = false;
}

// Draws into the frame buffer without touching the panel.
static void compose(const std::function<void()> &draw) {
  menuKeysUp = false;  // a menu screen lays them again
  display.setFullWindow();
  draw();
}

static void fullRefresh() {
  fastEnd();
  display.display(false);
  st.looseInk = true;
  uiKnown = true;
  partialCount = 0;
}

static void present(bool full, const std::function<void()> &draw) {
  // After 20 menu changes, a full refresh clears accumulated ghosting.
  const bool fast = !full && uiKnown && ++partialCount <= CLEAN_AFTER && fastBuffers();
  if (fast) memcpy(prevFrame, display._buffer, FRAME_BYTES);
  compose(draw);
  if (fast) fastScan(prevFrame, FRAMES_STATIC);
  else fullRefresh();
}

// Turns every pixel black once. Whatever is drawn next leaves no old shapes.
static void inkPanel() {
  memcpy(prevFrame, display._buffer, FRAME_BYTES);
  compose([] { display.fillScreen(GxEPD_BLACK); });
  fastScan(prevFrame, FRAMES_STATIC);
  syncKeys = false;
}

// Another menu screen: ink the panel before drawing it. Moving a cursor stays on
// the same screen and never blinks, and a click that is already waiting comes first.
static void presentScreen(char kind, const void *a, const void *b, bool full, const std::function<void()> &draw) {
  const size_t screen = ((size_t)a * 31 + (size_t)b) * 31 + kind;
  // Only screens that read the menu keys may sample them. Wi-Fi setup reads the
  // pins itself, and a half-seen press there would turn into a key much later.
  const bool clicked = strchr("clp", kind) && pollMenuPress();
  const bool clean = shownScreen && screen != shownScreen && !full && uiKnown &&
                     partialCount < CLEAN_AFTER && fastBuffers() && !clicked;
  shownScreen = screen;
  carouselMoved = false;
  if (clean) inkPanel();
  present(full, draw);
}

constexpr int MOTION_STEPS = 6;

// The same video showed how fast the ink follows short pulses. One takes a pixel
// 80% of the way, two 95% and four all the way, in both directions. More pulses
// only add time: each scan takes 57 ms.
constexpr int PULSES = 4;

// Two bit planes count the outstanding pulses for eight pixels at a time. If we
// reverse with p left, we only need to undo the 4-p scans already sent. After
// this scan that leaves 3-p (invert both bits). Restarting at three biases the
// moving edges.
static bool motionScan(uint8_t *counts) {
  static_assert(PULSES == 4, "one bit plane per power of two");
  bool any = false;
  for (int i = 0; i < FRAME_BYTES; i++) {
    const uint8_t target = display._buffer[i];
    uint8_t &lo = counts[i], &hi = counts[FRAME_BYTES + i];
    const uint8_t pending = lo | hi;
    const uint8_t changed = target ^ prevFrame[i];
    const uint8_t drive = pending | changed;
    hi ^= (pending & ~lo) | changed;
    lo ^= drive;
    maskB[i] = drive & ~target;
    maskW[i] = drive & target;
    prevFrame[i] = target;
    any |= drive;
  }
  sendMasks();
  return any;
}

static void watchMenuKeys(const void *) {
  pollMenuPress();
  delay(1);
}

// One bounded burst per click. A carousel can skip ahead for a pending
// menu press. Ploc feedback must not consume menu input.
static bool playPoses(const std::function<void(int)> &draw, bool inMenu, int firstPose) {
  auto *counts = (uint8_t *)calloc(2, FRAME_BYTES);
  if (!counts) return false;
  memcpy(prevFrame, display._buffer, FRAME_BYTES);
  fastBegin(FRAMES_MOTION);
  if (st.looseInk) {
    memset(maskB, 0, FRAME_BYTES);
    memset(maskW, 0, FRAME_BYTES);
    seatInk(prevFrame, prevFrame);
    for (int i = 0; i < 2; i++) sendMasks();
  }
  for (int pose = firstPose; pose <= MOTION_STEPS; pose++) {
    if (inMenu && pollMenuPress()) pose = MOTION_STEPS;
    draw(pose);
    motionScan(counts);
  }
  // Keep the landing as the only target. Reversing pixels here makes the
  // earlier captions flash together. At most three pulses remain, then HOLD.
  for (int i = 0; i < PULSES; i++) {
    if (!motionScan(counts)) break;
  }
  free(counts);
  return true;
}

static bool animateTransition(const std::function<void(int)> &draw, bool inMenu, int firstPose = 1) {
  if (!uiKnown || partialCount >= CLEAN_AFTER || !fastBuffers()) return false;
  if (!playPoses(draw, inMenu, firstPose)) return false;
  partialCount++;
  return true;
}

// ---------------------------------------------------------------- text
// All text goes through U8g2_for_Adafruit_GFX, which draws UTF-8: Latin-1 fonts for
// English, Portuguese, Spanish, French and German, and WenQuanYi (GB2312) for Chinese.
// A string with characters beyond Latin-1 (say, a Chinese meeting title while the
// badge is in Portuguese) switches to the Chinese font by itself.
enum class Font { Compact, CompactBold, Small, Regular, MenuBold, Bold, Large };

static U8G2_FOR_ADAFRUIT_GFX u8g;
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
      case Font::CompactBold:
      case Font::Small: return u8g2_font_wqy12_t_gb2312;
      case Font::Regular:
      case Font::MenuBold:
      case Font::Bold: return u8g2_font_wqy14_t_gb2312;
      default: return u8g2_font_wqy16_t_gb2312;
    }
  }
  switch (f) {
    case Font::Compact: return u8g2_font_helvR08_tf;
    case Font::CompactBold: return u8g2_font_helvB08_tf;
    case Font::Small: return u8g2_font_helvR10_tf;
    case Font::Regular: return u8g2_font_helvR12_tf;
    case Font::MenuBold: return u8g2_font_helvB10_tf;
    case Font::Bold: return u8g2_font_helvB12_tf;
    default: return u8g2_font_helvB18_tf;
  }
}

static void textInit() {
  static bool done = false;
  if (done) return;
  u8g.begin(display);
  u8g.setFontMode(1);  // transparent background
  u8g.setFontDirection(0);
  done = true;
}

static void useFont(Font f) {
  textInit();
  curFont = f;
}

static uint16_t inkColor = GxEPD_BLACK;
static void textColor(uint16_t c) {
  textInit();
  inkColor = c;
  u8g.setForegroundColor(c);
}

// Plic, the upper button, is a falling drop. Ploc is the drop hitting the water.
// The same symbols are cut into the printed buttons. Text can hold them too: \1 and \2.
constexpr int KEY_ART_H = 11;
static int keyArtWidth(int button) { return button ? 11 : 9; }

static void drawKeyArt(int button, int x, int y, uint16_t ink) {
  static const char *const art[] = {
    "....#...." "....#...." "...###..." "...###..." "..#####.." ".#######." ".#######." "#########" "#########" ".#######."
    "..#####..",
    ".....#....." ".....#....." "....###...." "...#####..." "...#####..." "....###...." "..........." ".##.....##."
    "##.......##" ".##.....##." "...#####...",
  };
  const int w = keyArtWidth(button);
  for (int i = 0; i < w * KEY_ART_H; ++i)
    if (art[button][i] == '#') display.drawPixel(x + i % w, y + i / w, ink);
}

static void at(int x, int y) { curX = x, curY = y; }

static void pickFont(const char *s) {
  textInit();
  u8g.setFont(fontData(curFont, langIsCjk() || beyondLatin1(s)));
  u8g.setFontMode(1);  // the library turns transparency off on every font change
}

static uint16_t textWidth(const char *s) {
  pickFont(s);
  int symbols = 0;
  for (const char *c = s; (c = strpbrk(c, "\1\2")); ++c) symbols += keyArtWidth(*c - 1);
  return u8g.getUTF8Width(s) + symbols;  // the font has no width for them
}

static void put(const char *s) {
  pickFont(s);
  if (const char *c = strpbrk(s, "\1\2")) {
    String before(s);
    before.remove(c - s);
    put(before.c_str());
    drawKeyArt(*c - 1, curX, curY - KEY_ART_H + 1, inkColor);
    curX += keyArtWidth(*c - 1);
    return put(c + 1);
  }
  u8g.drawUTF8(curX, curY, s);
  curX += u8g.getUTF8Width(s);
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

constexpr int HEADER_H = 20;
constexpr uint16_t BLK = GxEPD_BLACK, WHT = GxEPD_WHITE;

static int shownPct() { return uiBattPct < 0 ? -1 : (uiBattPct + 2) / 5 * 5; }

// Two arrows chasing each other around a circle.
static void drawSyncIcon(int cx, int cy, bool vertical = false, uint16_t ink = BLK) {
  const uint16_t bg = ink == BLK ? WHT : BLK;
  for (int r = 6; r <= 7; r++) display.drawCircle(cx, cy, r, ink);
  if (vertical) {
    display.fillRect(cx - 1, cy - 9, 3, 18, bg);
    display.fillTriangle(cx + 4, cy + 2, cx + 4, cy + 9, cx, cy + 6, ink);
    display.fillTriangle(cx - 4, cy - 2, cx - 4, cy - 9, cx, cy - 6, ink);
    return;
  }
  display.fillRect(cx - 9, cy - 1, 18, 3, bg);
  display.fillTriangle(cx + 2, cy - 4, cx + 9, cy - 4, cx + 6, cy, ink);
  display.fillTriangle(cx - 2, cy + 4, cx - 9, cy + 4, cx - 6, cy, ink);
}

// The same compact readout stays in the upper right on every screen.
// Return its left edge so the title or a warning can fit beside it.
static int drawPower(int y = 6) {
  const int pct = shownPct();
  const bool icon = pct >= 0 && cfg.batteryDisplay != BatteryDisplay::Percent;
  const bool number = pct >= 0 && cfg.batteryDisplay != BatteryDisplay::Icon;
  constexpr int w = 16, h = 9, x = 193 - w;
  int left = x;
  if (icon) {
    display.drawRect(x, y, w, h, BLK);
    display.fillRect(x + w, y + 3, 2, 3, BLK);
    display.fillRect(x + 2, y + 2, ((w - 4) * pct + 50) / 100, h - 4, BLK);
  }
  if (number || pct < 0) {
    char t[16] = "USB";
    if (number) snprintf(t, sizeof t, "%d%%", pct);
    useFont(Font::Compact);
    textColor(BLK);
    left = (icon ? x - 4 : 194) - textWidth(t);
    at(left, y + 8);
    put(t);
  }
  if (uiCharging && pct >= 0) {
    left -= 9;
    display.fillTriangle(left + 5, y - 1, left, y + 5, left + 5, y + 5, BLK);
    display.fillTriangle(left + 3, y + 3, left + 8, y + 3, left + 3, y + 9, BLK);
  }
  return left;
}

static void drawHeader(const char *title = nullptr) {
  const int right = drawPower();
  textColor(BLK);
  if (title) {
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
  h = fnv(h, &v.wifiDown, 1);
  h = fnv(h, &v.lowBatt, 1);
  h = fnv(h, &cfg.showTitles, 1);
  h = fnv(h, &cfg.lang, 1);
  h = fnv(h, &cfg.batteryDisplay, 1);
  h = fnv(h, &cfg.weatherEnabled, 1);  // even the offline fallback has its own props
  h = fnv(h, &v.mood, 1);
  h = fnv(h, &v.holiday.costume, 1);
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
    const bool rest = v.duringRest();  // picks the sync scene, but a reminder hides Mood::Sleep
    h = fnv(h, &rest, 1);
    h = fnv(h, &st.tz, sizeof st.tz);
  }
  if (v.holiday.name) h = fnv(h, v.holiday.name, strlen(v.holiday.name));
  h = fnv(h, &uiCharging, 1);
  const int bucket = v.battPct < 0 ? -1 : (v.battPct + 2) / 5;
  h = fnv(h, &bucket, sizeof bucket);
  if (const Event *e = v.featured()) {
    const uint32_t minute = v.now / 60;
    h = fnv(h, &minute, sizeof minute);
    h = fnv(h, &st.tz, sizeof st.tz);
    h = fnv(h, &e->s, 8);  // start + end
    if (cfg.showTitles) h = fnv(h, e->t, strlen(e->t));
    timeline::blocks(v, *e, [&](int x, int w, timeline::Kind kind, bool clipped) {
      const uint8_t block[] = {uint8_t(x), uint8_t(w), uint8_t(kind), uint8_t(clipped)};
      h = fnv(h, block, sizeof block);
    });
  }
  if (v.screen == Screen::NoData) h = fnv(h, st.lastErr, strlen(st.lastErr));
  return h;
}

static void drawMessage(const char *title, const char *l1, const char *l2) {
  display.fillScreen(GxEPD_WHITE);
  drawHeader();
  textColor(GxEPD_BLACK);
  fitFont(title, Font::Large, Font::Bold, 188);
  printCentered(fit(title, 188).c_str(), 74);
  useFont(Font::Regular);
  if (l1) printWrapped(l1, 8, 110, 186, 20, 2);
  if (l2) printWrapped(l2, 8, 160, 186, 20, 2);
}

// ---------------------------------------------------------------- Tintinha

static void dither(int x, int y, int w, int h) {
  for (int j = 0; j < h; j++)
    for (int i = (j & 1); i < w; i += 2) display.drawPixel(x + i, y + j, BLK);
}

// The flag's 58 x 40 white field is part of the illustration. Fill just the
// interior so the holiday country still follows the language on the badge.
static void drawFlag(int x, int y) {
  static_assert(quintal::holiday_flag.width == 118 && quintal::holiday_flag.height == 109,
                "Check the flag position against the artwork");
  switch (cfg.lang) {
    case LANG_EN:
      for (int i = 0; i < 40; i += 6) display.fillRect(x, y + i, 58, 3, BLK);
      display.fillRect(x, y, 25, 21, BLK);
      for (int j = 3; j < 21; j += 4)
        for (int i = 2 + (j & 2); i < 24; i += 5) display.fillRect(x + i, y + j, 2, 2, WHT);
      break;
    case LANG_FR: display.fillRect(x, y, 19, 40, BLK), dither(x + 39, y, 19, 40); break;
    case LANG_DE: display.fillRect(x, y, 58, 13, BLK), dither(x, y + 13, 58, 14); break;
    case LANG_ES: dither(x, y, 58, 10), dither(x, y + 30, 58, 10); break;
    case LANG_ZH:
      dither(x, y, 58, 40);
      display.fillCircle(x + 11, y + 11, 6, WHT);
      for (int dy : {-8, -3, 3, 8}) display.fillCircle(x + (abs(dy) == 8 ? 19 : 23), y + 11 + dy, 2, WHT);
      break;
    default:  // Brazil
      dither(x, y, 58, 40);
      display.fillTriangle(x + 3, y + 20, x + 29, y + 3, x + 55, y + 20, WHT);
      display.fillTriangle(x + 3, y + 20, x + 29, y + 37, x + 55, y + 20, WHT);
      display.fillCircle(x + 29, y + 20, 10, BLK);
      for (int i = 0; i < 2; ++i) display.drawLine(x + 19, y + 17 + i, x + 39, y + 22 + i, WHT);
  }
}

#include "keys.h"
#include "status.h"

// Tintinha speaking outside the status screen: battery, balloon and a drawing
// that stands on `bottom` at the right edge.
static void scene(const quintal::Sprite &art, const char *words, int bottom) {
  drawPower(3);
  display.drawBitmap(200 - art.width, bottom - art.height, art.bits, art.width, art.height, BLK);
  plainBubble(words, 20);
}

static void drawPrompt(const View &v) {
  const Confirmation &prompt = *v.dialog;
  display.fillScreen(WHT);
  if (prompt.news) {
    char title[64];
    snprintf(title, sizeof title, "%s %s", tr(prompt.title), prompt.detail);
    useFont(Font::Regular);
    if (textWidth(title) > 136) strlcpy(title, prompt.detail, sizeof title);  // the version matters most
    drawHeader(title);
    const News &news = *prompt.news;
    const bool more = news.total > news.shown;
    // One size for the whole list.
    useFont(Font::Small);
    for (int i = 0; i < news.shown; ++i)
      if (textWidth(news.lines[i]) > 176) { useFont(Font::Compact); break; }
    for (int i = 0; i < news.shown; ++i) {
      const int y = 42 + 20 * i;
      char rest[32];
      const char *text = news.lines[i];
      if (more && i == news.shown - 1) {
        snprintf(rest, sizeof rest, tr(S_NEWS_MORE), news.total - i);
        text = rest;
      } else {  // a little drop for a bullet
        display.fillCircle(10, y - 4, 2, BLK);
        display.drawFastVLine(10, y - 9, 4, BLK);
      }
      at(18, y);
      put(fit(text, 176));
    }
    display.drawFastHLine(8, 115, 184, BLK);
  } else if (prompt.pictured) {
    scene(quintal::breakfast, tr(prompt.question), 119);
    fitFont(prompt.detail, Font::Bold, Font::MenuBold, 72);
    centeredAt(prompt.detail, 39, 84, 72, curFont);
    centeredAt(prompt.extra, 39, 101, 76, Font::Compact);
  } else {
    drawHeader(tr(prompt.title));
    textColor(BLK);
    const char *question = tr(prompt.question);
    fitFont(question, Font::Large, Font::Bold, 188);
    printCentered(fit(question, 188).c_str(), 54);
    useFont(Font::Regular);
    printCentered(fit(prompt.detail, 188).c_str(), prompt.extra ? 80 : 90);
    if (prompt.extra) printCentered(fit(prompt.extra, 188).c_str(), 102);
    display.drawFastHLine(8, 115, 184, BLK);
  }

  for (int i = 0; i < 2; i++) {
    const int y = 123 + 35 * i;
    const bool selected = v.choice == i;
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
    put(tr(i ? prompt.refuse : prompt.accept));
  }
  drawKeys({}, {});  // the two answers are the words. They stay until the question is answered
}

static void drawView(const View &v, int keyPose = MOTION_STEPS) {
  uiBattPct = v.battPct;
  switch (v.screen) {
    case Screen::Free:
    case Screen::Busy: drawPetView(v); break;
    case Screen::Confirm: drawPrompt(v); break;
    case Screen::NoData: drawMessage(tr(S_CANT_SYNC), st.lastErr, tr(v.wifiDown ? S_PRESS_WIFI : S_PRESS_PLOC)); break;
    case Screen::Critical: drawMessage(tr(S_CHARGE_ME), tr(S_BATT_EMPTY), tr(S_PRESS_AFTER)); break;
    case Screen::Maintenance: drawMessage(tr(S_USB_MODE), tr(S_AWAKE_FLASH), tr(S_SLEEPS_60)); break;
  }
  syncKeys = uiSyncing && uiTapped;
  if (syncKeys) drawKeys({tr(S_KEY_MENU)}, {nullptr, true}, keyPose);
}

// The frame buffer still holds whatever was drawn since the wake. Only deep sleep
// loses it. Then `from`, checked against the view hash, puts the picture back.
static bool restore(const View *from, bool syncing) {
  if (!uiKnown && from) {
    uiSyncing = syncing;
    compose([&] { drawView(*from); });
    uiSyncing = false;
    uiKnown = true;
  }
  return uiKnown;
}

void render(const View &v) {
  epdOn();
  const bool prompt = v.screen == Screen::Confirm;
  if (uiKnown && syncKeys && !uiSyncing && !prompt && fastBuffers()) changeKeys(inkKeyArea);
  if (prompt) display.epd2.setBusyCallback(watchMenuKeys);
  present(false, [&] { drawView(v); });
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
  restore(&from, fromSyncing);
  const bool prompt = to.screen == Screen::Confirm;
  // This image can stay up for hours, so the labels of a tapped sync leave no shadow on it.
  if (fromSyncing && uiTapped && !prompt) changeKeys(inkKeyArea);
  memcpy(prevFrame, display._buffer, FRAME_BYTES);
  uiSyncing = toSyncing;
  compose([&] { drawView(to); });
  uiSyncing = false;
  // Preserve a second tap even if it ends while the panel is still busy.
  if (prompt) display.epd2.setBusyCallback(watchMenuKeys);
  fastScan(prevFrame, FRAMES_STATIC);
  display.epd2.setBusyCallback(nullptr);
  uiKnown = true;
  epdOff();
}

// Get the panel ready for the menu. When it still shows `from`, put that image
// back in the frame buffer, so the first menu screen can skip the full refresh.
// Returns false if the image is unknown.
bool openMenuDisplay(const View *from, bool syncing) {
  epdOn();
  return fastBuffers() && restore(from, syncing);
}

// The menu already owns a live frame buffer. A wake from sleep must
// reconstruct the previous view or do one full redraw when it is unknown.
void showPrompt(const View &v, const View *from, bool syncing) {
  if (epdPowered) {
    display.epd2.setBusyCallback(watchMenuKeys);
    presentScreen('p', v.dialog, nullptr, false, [&] { drawView(v); });
    display.epd2.setBusyCallback(nullptr);
  } else if (from) renderSwap(*from, syncing, v, false);
  else render(v);
}

// The Ploc tap gets a single drop, a splash and a quarter turn. The last
// pose is the ordinary syncing mark so renderSwap can remove it exactly.
static void syncPose(const View &v, int pose) {
  const bool balloon = v.screen == Screen::Free || v.screen == Screen::Busy;
  const int cx = balloon ? 17 : 12, cy = balloon ? bubbleTop(v) + 12 : 10;
  const uint16_t ink = balloon ? WHT : BLK, bg = balloon ? BLK : WHT;
  display.fillRect(cx - 10, cy - 10, 21, 20, bg);
  if (pose <= 3) {
    const int y = cy - 6 + pose * 3, r = 3 + pose;
    display.fillTriangle(cx, y - r - 3, cx - r + 1, y - 2, cx + r - 1, y - 2, ink);
    display.fillCircle(cx, y, r, ink);
    display.fillCircle(cx - 2, y - 1, 1, bg);
  } else if (pose == 4) {
    display.fillRoundRect(cx - 8, cy + 1, 17, 7, 3, ink);
    for (int sign : {-1, 1}) {
      display.fillCircle(cx + sign * 8, cy - 3, 2, ink);
      display.fillCircle(cx + sign * 5, cy - 7, 1, ink);
    }
  } else drawSyncIcon(cx, cy, pose == 5, ink);
}

void renderSyncStart(const View *from, const View &v) {
  epdOn();
  const bool known = restore(from, false);
  uiSyncing = true;
  auto draw = [&](int pose) {
    drawView(v, cfg.motion == Motion::Off ? MOTION_STEPS : pose);
    syncPose(v, pose);
  };
  if (!fastBuffers()) {
    present(true, [&] { drawView(v); });
  } else {
    // A changed battery or a cache miss can require a full redraw. Show
    // the first pose right away, then move the sync icon and button labels.
    if (!known) present(true, [&] { draw(1); });
    if (cfg.motion == Motion::Off || !animateTransition(draw, false, known ? 1 : 2)) {
      // Keep rapid scans opt-in. Two standard partials still show feedback.
      if (known) present(false, [&] { draw(1); });
      present(false, [&] { draw(MOTION_STEPS); });
    }
  }
  uiSyncing = false;
  epdOff();
}

// ---------------------------------------------------------------- menu screens
constexpr int ROW_H = 22, VISIBLE_ROWS = 8;

// The outer captions sit closer to the icons. Only the centre needs room
// for the splash. Keep the cleanup below aligned with both widths.
constexpr int DROP_TOP = 8, DROP_END = 185, DROP_CENTER = 158;
constexpr int DROP_WIDTH = 58, DROP_EDGE = 48;

// Tilt the same teardrop around a horizontal axis at every depth. In
// the four smaller slots, join successive scanline edges into a thin rim.
static void dropTile(Str label, float pos, int cy, bool focus, bool splash, bool full = false) {
  constexpr int cx = DROP_WIDTH / 2;
  const float d = fabsf(pos), near = min(d, 1.f), far = min(d, 2.f) - near;
  const float angle = copysignf(.48f * near + .16f * far, pos);
  const float c = cosf(angle), slope = sinf(angle) / 200.f;
  const float zoom = .60f - .21f * near - .055f * far;
  const float width = splash ? .69f : zoom;
  const float height = splash ? .46f : zoom;
  if (splash) cy += 5;
  int prev = -1, bottom = 0;
  for (int y = max(DROP_TOP, cy - 26); y < min(DROP_END, cy + 26); ++y) {
    const float dy = y + .5f - cy;
    const float v = dy / (height * c - dy * slope);
    if (v < -40 || v >= 40) continue;
    // Straight sides tangent to a round base in the original 80 px tile.
    const float u = v < -19 ? (40 + v) * 1.08f : sqrtf(34 * 34 - (v - 6) * (v - 6));
    const int half = (int)(u * width / (1 + v * slope));
    if (prev < 0 && y == DROP_TOP && v > -35) prev = half;
    if (focus || prev < 0) display.drawFastHLine(cx - half, y, half * 2 + 1, BLK);
    else {
      display.drawLine(cx - prev, max(DROP_TOP, y - 1), cx - half, y, BLK);
      display.drawLine(cx + prev, max(DROP_TOP, y - 1), cx + half, y, BLK);
    }
    prev = half;
    bottom = y;
  }
  if (prev < 0) return;
  if (!focus) {
    if (bottom < DROP_END - 1) display.drawFastHLine(cx - prev, bottom, prev * 2 + 1, BLK);
    const int mid = cy + (int)roundf((pos > 0 ? 1.f : 8.f) * height * c);
    if (mid - 5 >= DROP_TOP && mid + 5 < DROP_END)
      drawSmallIcon(display, label, cx, mid, BLK);
    return;
  }
  if (full) {
    display.fillCircle(cx - 4, cy - (int)roundf(24 * height), 1, WHT);
    display.drawPixel(cx - 1, cy - (int)roundf(29 * height), WHT);
  } else {
    // Hollow until Ploc. The inside is the same shape, a little smaller.
    constexpr float inside = .82f;
    for (int y = max(DROP_TOP, cy - 26); y < min(DROP_END, cy + 26); ++y) {
      const float v = (y + .5f - cy - (splash ? 0.f : 1.5f)) / (height * inside * c);
      if (v < -40 || v >= 40) continue;
      const float u = v < -19 ? (40 + v) * 1.08f : sqrtf(34 * 34 - (v - 6) * (v - 6));
      const int half = (int)(u * width * inside);
      display.drawFastHLine(cx - half, y, half * 2 + 1, WHT);
    }
  }
  MenuIcon(display, cx, cy + 4, 1, full ? WHT : BLK, full ? BLK : WHT).draw(label);
  // Whatever sank below the ground. The footer is drawn afterward.
  if (cy > DROP_CENTER + 5) display.fillRect(0, DROP_END, DROP_WIDTH, 200 - DROP_END, WHT);
  if (pos == 0) {
    for (int sign : {-1, 1}) {
      display.fillCircle(cx + sign * (splash ? 24 : 19), DROP_CENTER + 19, splash ? 2 : 1, BLK);
      display.fillCircle(cx + sign * (splash ? 26 : 22), DROP_CENTER + 15, 1, BLK);
    }
    const int w = splash ? 20 : 13;
    display.drawFastHLine(cx - w, DROP_CENTER + 25, 2 * w + 1, BLK);
  }
}

static void dropCaption(const MenuItem &item, int cy, bool focus, float distance) {
  // The selected name and its value fit between the labels of the two buttons.
  const int x = DROP_WIDTH - (int)roundf(min(distance * .5f, 1.f) * (DROP_WIDTH - DROP_EDGE));
  const int room = 196 - x;
  const char *name = tr(item.label);
  textColor(BLK);
  if (!focus) {
    useFont(distance > 1.5f ? Font::Compact : Font::Small);
    // Reserve the upper-right corner for the battery in every pose.
    at(x, max(cy + (distance > 1.5f ? 5 : 6), HEADER_H + 6));
    put(fit(name, room));
    return;
  }
  const bool hasValue = item.value && item.value[0];
  fitFont(name, Font::Bold, Font::MenuBold, room);
  at(x, cy + (hasValue ? 0 : 7));
  put(fit(name, room));
  if (hasValue) {
    useFont(Font::Compact);
    at(x, cy + 13);
    put(fit(item.value, room));
  }
}

static void verticalCarousel(const MenuItem *items, int n, int cursor, int step, int pose) {
  // The selected drop has landed and the next ones wait above it. A short press
  // brings one down while the landed drop sinks into the ground. A long press
  // runs uphill, without the impact frame.
  static constexpr float down[MOTION_STEPS] = {.08f, .24f, .50f, .76f, 1.f, 1.f};
  static constexpr float up[MOTION_STEPS] = {.08f, .25f, .50f, .75f, .92f, 1.f};
  const float progress = (step < 0 ? up : down)[pose - 1];
  for (int i = -1; i <= 5; ++i) {
    const float pos = step * (progress - 1) - i;  // below the ground when positive
    const float distance = fabsf(pos);
    if (pos > .95f || distance > 4.65f) continue;
    const MenuItem &item = items[(cursor + n + i) % n];
    const float offset = 47.f * min(distance, 1.f) + 33.f * constrain(distance - 1, 0.f, 1.f) + 29.f * max(distance - 2, 0.f);
    const int cy = DROP_CENTER + (int)roundf(copysignf(offset, pos));
    const bool focus = distance < 0.5f || (distance == 0.5f && i == 0);
    dropTile(item.label, pos, cy, focus, step > 0 && i == 0 && pose == MOTION_STEPS - 1);
    if (pos < .3f && distance <= 4.16f) dropCaption(item, cy, focus, distance);
  }
}

// Ploc: the drop fills, bursts and floods the panel. The next screen needs that
// black anyway, to clear the old one, and comes out of the ink. Every pixel only
// ever turns black here. A waiting click skips to the end.
void plocMenu(Str label) {
  if (cfg.motion == Motion::Off) return;
  constexpr int cx = DROP_WIDTH / 2, cy = DROP_CENTER + 14;
  const auto drop = [](int dx, int dy, int r) { display.fillCircle(cx + dx, cy + dy, r, BLK); };
  display.epd2.setBusyCallback(watchMenuKeys);
  animateTransition([&](int pose) {
    switch (pose) {
      case 2:
        display.fillRect(0, DROP_CENTER - 27, DROP_WIDTH - 1, DROP_END - DROP_CENTER + 27, WHT);
        return dropTile(label, 0, DROP_CENTER, true, true, true);
      case 3:
        drop(0, 0, 34); drop(-24, -46, 4); drop(2, -58, 5); drop(30, -44, 4); drop(50, -18, 3);
        return;
      case 4:
        drop(0, 0, 82); drop(-10, -100, 5); drop(44, -88, 6); drop(86, -50, 5); drop(100, -8, 4);
        return;
      case 5: return drop(0, 0, 150);
      default: display.fillScreen(BLK);
    }
  }, true, 2);
  display.epd2.setBusyCallback(nullptr);
  menuKeysUp = false;
}

void drawCarousel(const char *footer, const MenuItem *items, int n, int cursor, bool full, int step) {
  const bool keysIn = !menuKeysUp;
  auto draw = [&](int pose) {
    display.fillScreen(WHT);
    verticalCarousel(items, n, cursor, step, pose);
    drawPower();
    if (footer) {
      textColor(BLK);
      useFont(Font::Compact);
      at(8, 196);
      put(fit(footer, 100));
    }
    // The next items wait above, so the position climbs too. It ends right over
    // the label of the button that moves it.
    for (int i = 0; i < n; i++) {
      const int y = 109 - 13 * i;
      if (i == cursor) display.fillRoundRect(189, y - 6, 7, 13, 3, BLK);
      else display.drawCircle(192, y, 2, BLK);
    }
    const Str leave = footer ? S_W_BACK : S_EXIT;  // only a submenu has a footer
    layMenuKeys({tr(S_KEY_NEXT)}, {tr(cursor == n - 1 ? leave : S_KEY_OPEN)}, keysIn ? pose : MOTION_STEPS);
  };
  // Also listen on a static step, a full refresh and the final settling scans.
  display.epd2.setBusyCallback(watchMenuKeys);
  if (!step || full || cfg.motion == Motion::Off || !animateTransition(draw, true))
    presentScreen('c', footer, nullptr, full, [&] { draw(MOTION_STEPS); });
  carouselMoved = step;
  display.epd2.setBusyCallback(nullptr);
}

void closeMenuDisplay() {
  // The status may stay up for hours. Turn the panel black once, which moves every
  // white pixel, and let render() draw the status over it. Both take a partial,
  // not the seconds of a full refresh. If a full refresh is due it still needs the
  // ink: alone it can leave the rim of the moving drop.
  if (!uiKnown || !fastBuffers()) return epdOff();
  inkPanel();
}

// The first row is at the bottom and the next ones wait above it, like the drops
// in the carousel. Plic, the upper button, always climbs. Back ends up on top.
void drawList(const char *title, const Row *rows, int n, int cursor, bool full) {
  const int first = constrain(cursor - VISIBLE_ROWS / 2 + 1, 0, max(0, n - VISIBLE_ROWS));
  // Going around the end of a long list replaces every row at once. The old
  // texts shine through the black selection, so treat it as another screen.
  static int shownFirst = 0;
  if (abs(first - shownFirst) > 1) shownScreen ^= 1;
  shownFirst = first;
  const int shown = min(n, VISIBLE_ROWS);
  const auto place = [&](int i) { return shown - 1 - (i - first); };  // 0 is right below the title
  display.epd2.setBusyCallback(watchMenuKeys);
  presentScreen('l', title, rows, full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawHeader(title);

    useFont(Font::Regular);
    for (int i = first; i < first + shown; i++) {
      const Row &r = rows[i];
      const int y = HEADER_H + 2 + place(i) * ROW_H;
      const bool sel = i == cursor;
      const uint16_t fg = sel ? GxEPD_WHITE : GxEPD_BLACK;
      if (sel) display.fillRoundRect(2, y, 196, ROW_H, 6, BLK);
      textColor(fg);

      int x = 6;
      if (r.check >= 0) {
        display.drawRect(x, y + 5, 12, 12, fg);
        if (r.check) display.fillRect(x + 3, y + 8, 6, 6, fg);
        x += 18;
      }
      int valueW = 0;
      if (r.value[0]) {
        const int room = max(80, 194 - x - 6 - (int)textWidth(r.text));
        if (textWidth(r.value) > room) fitFont(r.value, Font::Small, Font::Compact, room);
        const String v = fit(r.value, room);
        valueW = textWidth(v.c_str());
        at(194 - valueW, y + 16);
        put(v);
        useFont(Font::Regular);
        valueW += 6;
      }
      at(x, y + 16);
      put(fit(r.text, 194 - x - valueW));
    }
    // Scroll hints when the list is longer than the screen.
    if (first + VISIBLE_ROWS < n) display.fillTriangle(194, HEADER_H + 3, 190, HEADER_H + 7, 198, HEADER_H + 7, GxEPD_BLACK);
    if (first > 0) display.fillTriangle(194, 198, 190, 194, 198, 194, GxEPD_BLACK);
    if (n == 0) {
      textColor(GxEPD_BLACK);
      printCentered(tr(S_NOTHING_HERE), 110);
    }
    // Every list ends with Back. A label must not hide the value being changed.
    const int row = place(cursor);
    const char *select = tr(cursor == n - 1 ? S_W_BACK : S_KEY_SELECT);
    layMenuKeys({row == 4 || row == 5 ? nullptr : tr(S_KEY_NEXT)}, {row == 7 ? nullptr : select});
  });
  display.epd2.setBusyCallback(nullptr);
}

void drawLines(const char *title, const char *const *lines, int n, bool full) {
  presentScreen('t', title, lines, full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawHeader(title);
    textColor(GxEPD_BLACK);
    for (int i = 0; i < n && i < VISIBLE_ROWS; i++) {
      fitFont(lines[i], Font::Regular, Font::Small, 188);
      if (textWidth(lines[i]) > 188) useFont(Font::Compact);
      at(6, HEADER_H + 18 + i * ROW_H);
      put(fit(lines[i], 188));
    }
  });
}

void drawQrScreen(const char *title, const char *qrText, const char *const *lines, int n, bool full) {
  static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(8)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(8)];
  const bool ok = qrcodegen_encodeText(qrText, tmp, qr, qrcodegen_Ecc_LOW, 1, 8, qrcodegen_Mask_AUTO, true);
  presentScreen('q', qrText, nullptr, full, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawHeader(title);
    int bottom = HEADER_H + 4;
    if (ok) {
      const int size = qrcodegen_getSize(qr);
      const int scale = max(1, min(4, 124 / size));
      const int px = size * scale, x0 = (200 - px) / 2, y0 = HEADER_H + 6;
      for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
          if (qrcodegen_getModule(qr, x, y)) display.fillRect(x0 + x * scale, y0 + y * scale, scale, scale, GxEPD_BLACK);
      bottom = y0 + px;
    }
    textColor(GxEPD_BLACK);
    for (int i = 0; i < n; i++) {
      fitFont(lines[i], Font::Regular, Font::Small, 192);
      if (textWidth(lines[i]) > 192) useFont(Font::Compact);
      printCentered(lines[i], bottom + 20 + i * 20);
    }
  });
}

// ---------------------------------------------------------------- battery chart
// Phone-style battery history: charge over time, with time on the cable as a black
// strip under the chart. Points come from wakes that happened anyway.
void drawBatteryChart() {
  presentScreen('b', nullptr, nullptr, false, [&] {
    display.fillScreen(GxEPD_WHITE);
    drawHeader(tr(S_BATTERY));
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
// Half the width of a drop at row y: straight sides tangent to a round base.
constexpr int GAUGE_H = 62, GAUGE_R = 22;
static int gaugeHalf(int y) {
  constexpr float r2 = (GAUGE_R + .5f) * (GAUGE_R + .5f), center = GAUGE_H - GAUGE_R - 1;
  if (y < 0 || y >= GAUGE_H) return -1;
  const float tangent = center - r2 / center;
  if (y < tangent) return int(y * sqrtf(r2 - (center - tangent) * (center - tangent)) / tangent);
  return int(sqrtf(max(0.f, r2 - (y - center) * (y - center))));
}

// The outline is two pixels thick. A white gap separates it from the ink.
static void drawGauge(int cx, int top, int pct) {
  auto layer = [&](int inset, int from, uint16_t ink) {
    for (int y = from; y < GAUGE_H; ++y) {
      const int half = min(gaugeHalf(y) - inset, min(gaugeHalf(y - inset), gaugeHalf(y + inset)));
      if (half >= 0) display.drawFastHLine(cx - half, top + y, 2 * half + 1, ink);
    }
  };
  layer(0, 0, BLK);
  layer(2, 0, WHT);
  layer(4, GAUGE_H - 4 - (GAUGE_H - 8) * constrain(pct, 0, 100) / 100, BLK);
}

void drawUpdating(const char *version, int pct) {
  epdOn();
  presentScreen('u', nullptr, nullptr, pct == 0, [&] {
    display.fillScreen(WHT);
    scene(quintal::focused, tr(S_FILLING), 140);
    drawGauge(38, 62, pct);
    char text[64];
    snprintf(text, sizeof text, "%d%%", constrain(pct, 0, 100));
    centeredAt(text, 38, 139, 72, Font::CompactBold);
    fitFont(tr(S_UPDATING), Font::Large, Font::Bold, 188);
    centeredAt(tr(S_UPDATING), 100, 171, 188, curFont);
    snprintf(text, sizeof text, "v%s · %s", version, tr(S_DONT_UNPLUG));
    centeredAt(text, 100, 191, 188, Font::Compact);
  });
}

void drawUpdateFailed() {
  presentScreen('f', nullptr, nullptr, true, [&] {
    display.fillScreen(WHT);
    scene(quintal::sick, tr(S_UPDATE_OOPS), 140);
    fitFont(tr(S_UPDATE_FAILED), Font::Large, Font::Bold, 188);
    centeredAt(tr(S_UPDATE_FAILED), 100, 171, 188, curFont);
    centeredAt(tr(S_PRESS_ANY), 100, 191, 188, Font::Compact);
  });
}

#include "paneltest.h"
#include "paneltour.h"
