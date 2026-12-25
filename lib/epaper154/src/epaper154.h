// Fast updates for the 200 x 200 e-paper of the Waveshare ESP32-S3-ePaper-1.54 V2
// (SSD1681), on top of GxEPD2. Everything a drawing needs from the panel is here,
// and nothing about what is drawn. sim/ has a panel that behaves the same on a PC.
#pragma once
#include <SPI.h>
#include <Adafruit_GFX.h>
// The fast path below needs GxEPD2's frame buffer and raw command calls, which the
// library keeps private. Include GxEPD2 through this file only, in one source file.
#define private public
#define protected public
#include <GxEPD2_BW.h>
#undef private
#undef protected
#include <functional>

namespace epaper154 {
constexpr int SIZE = 200, FRAME_BYTES = SIZE / 8 * SIZE;
// Length of a scan. A short pulse takes 57 ms, a whole update 379 ms.
constexpr uint8_t SHORT = 0;   // skip G0 and drive once with G1 A
constexpr uint8_t WHOLE = 15;  // full stock strength, enough by itself
// How fast the ink follows short pulses, measured on a video of a badge: one takes a
// pixel 80% of the way, two 95% and four all the way, in both directions. More pulses
// only add time.
constexpr int PULSES = 4;
constexpr int CLEAN_AFTER = 20;  // changes before a full refresh clears accumulated ghosting

// A normal partial refresh drives every pixel and powers the panel's high-voltage
// supply up and down each time. Here, for each update, two masks go into the
// controller's RAM planes: pixels that turn black, and pixels that turn white.
// Every other pixel is held (not driven), so nothing else on screen flickers, and
// the supply stays on between updates (a menu step skips ~2 x 90 ms of power ramp).
//
// Adapted from InkBoy's SSD1681 driver (MIT License, Copyright (c) 2026 kuslota,
// github.com/kuslota/esp32-ws154, components/ssd1681_fast/ssd1681_fast.c).
// The waveform is Waveshare's own 1.54" V2 partial LUT (from their e-Paper repo,
// as InkBoy uses it) with the two "no change" rows zeroed and the main phase length
// set per call. It's loaded with the volatile LUT command 0x32 only; never 0x30,
// which would program the controller's one-time memory.
inline const uint8_t WS_PARTIAL[159] = {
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

struct Pins { int cs, dc, rst, busy, power, sck, mosi; };
using Draw = std::function<void()>;

class Panel {
 public:
  GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> gfx;  // draw here
  bool known = false;  // the frame buffer is what the panel shows. Deep sleep loses it
  bool powered = false;
  int changes = 0;  // since the last full refresh
  // Work buffers. Use them only between two updates, after ready().
  uint8_t *before = nullptr, *black = nullptr, *white = nullptr;

  // `loose` has to survive deep sleep together with the picture. See seat().
  Panel(const Pins &pins, uint8_t &loose)
      : gfx(GxEPD2_154_D67(pins.cs, pins.dc, pins.rst, pins.busy)), pins(pins), loose(loose) {}

  // False without memory for fast updates. show() then does full refreshes.
  bool ready() {
    if (!before) {
      before = (uint8_t *)malloc(FRAME_BYTES);
      black = (uint8_t *)malloc(FRAME_BYTES);
      white = (uint8_t *)malloc(FRAME_BYTES);
    }
    return before && black && white;
  }

  // Called over and over while the panel is busy, to notice a tap. nullptr stops.
  void whileBusy(void (*poll)(const void *)) { gfx.epd2.setBusyCallback(poll); }

  void on() {
    if (powered) return;
    digitalWrite(pins.power, LOW);
    delay(10);
    SPI.begin(pins.sck, -1, pins.mosi, pins.cs);
    // GxEPD2 would blank the panel before the first full refresh. A full refresh
    // drives every pixel anyway, so that only doubles the wait.
    gfx.init(0, false, 10, false);
    gfx.setRotation(0);
    powered = true;
    changes = 0;
  }

  // The picture stays without power.
  void off() {
    if (!powered) return;
    end();
    gfx.hibernate();
    SPI.end();
    digitalWrite(pins.power, HIGH);
    powered = false;
  }

  // Draws into the frame buffer without touching the panel.
  void compose(const Draw &draw) {
    gfx.setFullWindow();
    draw();
  }

  // Everything black and white a few times, two seconds. Clears all ghosting.
  void refresh() {
    end();
    gfx.display(false);
    loose = true;
    known = true;
    changes = 0;
  }

  // A new picture: only what changed, or a full refresh when asked for or due.
  void show(bool full, const Draw &draw) {
    const bool fast = !full && known && ++changes <= CLEAN_AFTER && ready();
    if (fast) memcpy(before, gfx._buffer, FRAME_BYTES);
    compose(draw);
    if (fast) scan(before, WHOLE);
    else refresh();
  }

  // The same without counting. The panel must show the frame buffer, and be ready().
  void change(const Draw &draw) {
    memcpy(before, gfx._buffer, FRAME_BYTES);
    draw();
    scan(before, WHOLE);
  }

  // Turns every pixel black once. Whatever is drawn next leaves no old shapes.
  void ink() {
    change([&] { compose([&] { gfx.fillScreen(GxEPD_BLACK); }); });
  }

  // An animation that ends in a still picture. Moving pixels may reverse at any time
  // and always get as much drive one way as the other. False if a full refresh is due,
  // the picture is unknown or memory is short: nothing happened, so use show().
  // `skip` jumps to the last pose, for a tap that is already waiting.
  bool animate(int first, int last, const std::function<void(int pose)> &draw, bool (*skip)() = nullptr) {
    if (!known || changes >= CLEAN_AFTER || !ready()) return false;
    auto *counts = (uint8_t *)calloc(2, FRAME_BYTES);
    if (!counts) return false;
    memcpy(before, gfx._buffer, FRAME_BYTES);
    begin(SHORT);
    if (loose) {
      clearMasks();
      seat(before, before);
      for (int i = 0; i < 2; i++) sendMasks();
    }
    for (int pose = first; pose <= last; pose++) {
      if (skip && skip()) pose = last;
      draw(pose);
      step(counts);
    }
    // Keep the landing as the only target. Reversing pixels here makes the
    // earlier captions flash together. At most three pulses remain, then HOLD.
    for (int i = 0; i < PULSES; i++) {
      if (!step(counts)) break;
    }
    free(counts);
    changes++;
    return true;
  }

  // Drives only the pixels that differ between `from` and the frame buffer.
  void scan(const uint8_t *from, uint8_t frames) {
    const uint8_t *to = gfx._buffer;  // bit set = white
    bool any = false;
    for (int i = 0; i < FRAME_BYTES; i++) {
      black[i] = from[i] & ~to[i];
      white[i] = ~from[i] & to[i];
      any |= black[i] | white[i];
    }
    if (!any) return;
    if (loose) seat(from, to);
    begin(frames);
    sendMasks();
  }

  void clearMasks() {
    memset(black, 0, FRAME_BYTES);
    memset(white, 0, FRAME_BYTES);
  }

  // Drives what is in the masks, whatever the frame buffer says. For measurements:
  // black that is not in the mask fades. Refresh fully afterward. Returns the time
  // the scan took, in ms.
  uint32_t drive(uint8_t frames) {
    begin(frames);
    // Leave the border alone. It also tells the simulated panel that these scans
    // stop halfway on purpose.
    data(0x3C, 0xC0);
    const uint32_t t0 = millis();
    sendMasks();
    return millis() - t0;
  }

 private:
  const Pins pins;
  uint8_t &loose;
  bool fastOn = false;
  uint8_t fastFrames = 0;

  void command(uint8_t c) { gfx.epd2._writeCommand(c); }
  void data(const uint8_t *d, uint16_t n) { gfx.epd2._writeData(d, n); }
  void data(uint8_t c, uint8_t d) { command(c); gfx.epd2._writeData(d); }
  void wait() { gfx.epd2._waitWhileBusy("fast", 1000); }
  void activate(uint8_t control) { data(0x22, control); command(0x20); wait(); }

  void begin(uint8_t frames) {
    if (fastOn && fastFrames == frames) return;
    if (fastOn) activate(0x03);  // analog off before reloading the LUT
    command(0x12);  // software reset: registers to defaults, RAM kept
    delay(10);
    wait();
    const uint8_t gates[] = {199, 0, 0};
    command(0x01); data(gates, 3);
    data(0x11, 0x03);  // same RAM layout as GxEPD2: X then Y increasing
    const uint8_t xw[] = {0, 24}, yw[] = {0, 0, 199, 0};
    command(0x44); data(xw, 2);
    command(0x45); data(yw, 4);
    data(0x18, 0x80);  // internal temperature sensor
    uint8_t lut[153];
    memcpy(lut, WS_PARTIAL, sizeof lut);
    lut[1] = lut[37] = 0;  // HOLD rows: unchanged pixels get no drive
    lut[60] = frames;
    if (frames == SHORT) lut[68] = 0;  // InkBoy single scan: skip G1 B (idle)
    command(0x32); data(lut, sizeof lut);
    wait();
    data(0x3F, WS_PARTIAL[153]);
    data(0x03, WS_PARTIAL[154]);
    command(0x04); data(WS_PARTIAL + 155, 3);
    data(0x2C, WS_PARTIAL[158]);
    const uint8_t opts[10] = {0};  // RAM ping-pong off: we write both planes every scan
    command(0x37); data(opts, sizeof opts);
    data(0x3C, 0x80);
    activate(0xC0);  // analog on, and it stays on between scans
    fastOn = true;
    fastFrames = frames;
  }

  // Analog off, and make GxEPD2 set the controller up again from scratch.
  void end() {
    if (!fastOn) return;
    activate(0x03);
    fastOn = false;
    gfx.epd2._init_display_done = false;
    gfx.epd2._power_is_on = false;
  }

  // A video of a badge showed that the first power-up after a full refresh takes
  // 30% (left) to 60% (right) of the ink from every black pixel nobody drives.
  // It happens once. After that black stays black, also through later power-ups.
  // So the first update must drive the pixels that stay black as well.
  void seat(const uint8_t *from, const uint8_t *to) {
    for (int i = 0; i < FRAME_BYTES; i++) black[i] |= ~from[i] & ~to[i];
    loose = false;
  }

  void sendMasks() {
    const uint8_t zero[2] = {0, 0};
    data(0x4E, 0); command(0x4F); data(zero, 2);
    command(0x26); data(black, FRAME_BYTES);  // R plane: drive black
    data(0x4E, 0); command(0x4F); data(zero, 2);
    command(0x24); data(white, FRAME_BYTES);  // BW plane: drive white
    activate(0x0C);
  }

  // Two bit planes count the outstanding pulses for eight pixels at a time. If we
  // reverse with p left, we only need to undo the 4-p scans already sent. After
  // this scan that leaves 3-p (invert both bits). Restarting at three biases the
  // moving edges.
  bool step(uint8_t *counts) {
    static_assert(PULSES == 4, "one bit plane per power of two");
    bool any = false;
    for (int i = 0; i < FRAME_BYTES; i++) {
      const uint8_t target = gfx._buffer[i];
      uint8_t &lo = counts[i], &hi = counts[FRAME_BYTES + i];
      const uint8_t pending = lo | hi;
      const uint8_t changed = target ^ before[i];
      const uint8_t drive = pending | changed;
      hi ^= (pending & ~lo) | changed;
      lo ^= drive;
      black[i] = drive & ~target;
      white[i] = drive & target;
      before[i] = target;
      any |= drive;
    }
    sendMasks();
    return any;
  }
};
}  // namespace epaper154
