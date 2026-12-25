#pragma once
#include <Adafruit_GFX.h>
#include "audit.h"

// Adafruit GFX and the U8g2 fonts do the real drawing. Replace only the panel:
// it keeps its pixels without power and applies the two masks from epaper154::Panel.
// Anything a real panel would not forgive stops the program here.
constexpr uint16_t GxEPD_BLACK = 0, GxEPD_WHITE = 0xffff;
struct GxEPD2_154_D67 {
  static constexpr int HEIGHT = 200;
  bool _init_display_done = false, _power_is_on = false;
  bool _initial_write = true, _initial_refresh = true;
  uint8_t command = 0, control = 0;
  bool motion = false, driving = false;
  const uint8_t *drawing = nullptr;  // independent of the two controller masks
  sim::Frame black{}, white{};
  bool haveBlack = false, haveWhite = false;
  int loose = 0;  // scans that must drive black again after a full refresh
  bool raw = false;  // the panel test stops short of the drawing on purpose
  uint8_t level[40000]{};
  void (*busy)(const void *) = nullptr;
  GxEPD2_154_D67(int, int, int, int) {}
  void setBusyCallback(void (*f)(const void *)) { busy = f; }
  void waitMs(uint32_t ms) {
    if (!busy) return delay(ms);
    for (uint32_t i = 0; i < ms; i++) busy(nullptr);
  }
  void _waitWhileBusy(const char *, int) {
#ifdef __EMSCRIPTEN__
    if (command == 0x20 && control == 0x0C) waitMs(motion ? sim::panelLog().scanMs : sim::panelLog().partialMs);
#else
    if (command == 0x20) waitMs(sim::panelLog().scanMs);
#endif
  }
  void _writeCommand(uint8_t c) {
    assert(c != 0x30);  // never program waveform memory
    command = c;
    if (c != 0x20) return;
    // Writing either RAM plane alone has no visible effect. Only the
    // refresh activation consumes the pair. Power on/off must stay idle.
    if (control == 0x0C) {
      assert(haveBlack && haveWhite);
      activate();
      haveBlack = haveWhite = false;
    } else {
      assert((control == 0xC0 || control == 0x03) && !haveBlack && !haveWhite && !driving);
    }
  }
  void _writeData(uint8_t value) {
    if (command == 0x22) control = value;
    if (command == 0x3C) raw = value != 0x80;
  }
  void _writeData(const uint8_t *data, uint16_t size) {
    if (command == 0x32) {
      assert(!driving && size == 153 && data[1] == 0 && data[37] == 0);
      motion = data[60] == 0;
      assert(data[67] == 1 && data[68] == (motion ? 0 : 1));
      return;
    }
    if (command != 0x24 && command != 0x26) return;
    assert(size == black.size());
    bool &ready = command == 0x26 ? haveBlack : haveWhite;
    assert(!ready);
    memcpy((command == 0x26 ? black : white).data(), data, size);
    ready = true;
  }
  // Ink moves by what the masks say, whatever the drawing says.
  void activateRaw() {
    auto &panel = sim::panelLog().panel;
    for (size_t i = 0; i < panel.size(); i++) {
      assert(!(black[i] & white[i]));
      for (int b = 0; b < 8; b++) {
        uint8_t &ink = level[i * 8 + b];
        if (!rawInk) ink = panel[i] >> b & 1 ? 8 : 0;
        const int step = motion ? 2 : 8;
        if (black[i] >> b & 1) ink = max(0, ink - step);
        if (white[i] >> b & 1) ink = min(8, ink + step);
      }
    }
    rawInk = true;
    for (size_t i = 0; i < panel.size(); i++) panel[i] = (panel[i] & ~black[i]) | white[i];
    ++sim::panelLog().rawScans;
    show();
    sim::panelLog().levels.assign(level, level + sizeof level);
#ifdef __EMSCRIPTEN__
    sim::web::frame((motion ? 2 : 1) | (loose ? sim::web::FADED : 0), panel.data(), level);
#endif
    loose = 0;  // the test shows the fading on purpose
  }
  bool rawInk = false;
  void activate() {
    auto &panel = sim::panelLog().panel;
    if (raw) return activateRaw();
    // On a real panel the first power-up after a full refresh fades every black
    // pixel that is not driven. A short pulse needs a second one to recover.
    if (loose && motion) {
      for (size_t i = 0; i < panel.size(); i++) assert(!white[i] && black[i] == uint8_t(~panel[i]));
      --loose;
      return;
    }
    bool any = false;
    if (motion && !driving) {
      sim::panelLog().drivenBlack.fill(0);
      sim::panelLog().drivenWhite.fill(0);
    }
    for (size_t i = 0; i < panel.size(); i++) {
      assert(!(black[i] & white[i]));
      const uint8_t target = (panel[i] & ~black[i]) | white[i];
      if (!motion) {
        assert(target == drawing[i]);
        assert(uint8_t(black[i] | white[i]) == uint8_t((panel[i] ^ drawing[i]) | (loose ? ~panel[i] & ~drawing[i] : 0)));
      } else {
        // Start at a settled black (0) or white (8). A short drive can
        // move one level, even when the target reversed on the last scan.
        const uint8_t drive = black[i] | white[i];
        any |= drive;
        sim::panelLog().drivenBlack[i] |= black[i];
        sim::panelLog().drivenWhite[i] |= white[i];
        for (int b = 0; b < 8; b++) {
          uint8_t &ink = level[i * 8 + b];
          const int bit = 1 << b;
          if (!driving) ink = (panel[i] & bit) ? 8 : 0;
          const int goal = (target & bit) ? 8 : 0;
          assert((ink != goal) == ((drive & bit) != 0));
          if (drive & bit) {
            const int delta = (white[i] & bit) ? 2 : -2;  // four pulses from end to end
            ink += delta;
            sim::panelLog().netDrive[i * 8 + b] += delta;
            assert(ink <= 8);
          }
        }
      }
      panel[i] = target;
    }
    if (!motion) loose = 0;
    if (motion) sim::auditScan(drawing, level, !any);
#ifdef __EMSCRIPTEN__
    sim::web::frame(!motion ? 1 : any ? 2 : 3, drawing, motion ? level : nullptr);
    if (!any) {
      sim::panelLog().scans.clear();
      sim::panelLog().holds.clear();
      sim::panelLog().frames.clear();
      sim::panelLog().shownAt.clear();
    }
#endif
    if (motion && any) {
      driving = true;
      sim::panelLog().scans.push_back(panel);
      return;
    }
    if (motion) {
      assert(driving);
      driving = false;
      sim::panelLog().holds.push_back(sim::panelLog().scans.size());
    }
    if (std::all_of(panel.begin(), panel.end(), [](uint8_t b) { return !b; })) sim::panelLog().inks++;
    else show();
  }
  static void show() {
    sim::panelLog().frames.push_back(sim::panelLog().panel);
    sim::panelLog().shownAt.push_back(millis());
  }
};

template <typename Driver, int H>
struct GxEPD2_BW : Adafruit_GFX {
  Driver epd2;
  uint8_t _buffer[200 * H / 8]{};
  GxEPD2_BW(Driver driver) : Adafruit_GFX(200, H), epd2(driver) {}
  void setFullWindow() {}
  void init(int, bool initial, int, bool) {
    epd2.drawing = _buffer;
    epd2._initial_write = epd2._initial_refresh = initial;
  }
  void hibernate() {
    assert(!epd2.driving && !epd2.busy && !epd2.haveBlack && !epd2.haveWhite);
    // A wrong previous-frame assumption in renderSwap would leave stale pixels.
    assert(memcmp(_buffer, sim::panelLog().panel.data(), sizeof _buffer) == 0);
  }
  void display(bool) {
    assert(!epd2.driving);
    sim::panelLog().fullRefreshes++;
    sim::panelLog().blankings += epd2._initial_write;
    epd2._initial_write = epd2._initial_refresh = epd2.rawInk = false;
    epd2.loose = 2;
#ifdef __EMSCRIPTEN__
    sim::web::frame(0, _buffer);
#endif
    epd2.waitMs(sim::panelLog().fullRefreshMs);
    memcpy(sim::panelLog().panel.data(), _buffer, sizeof _buffer);
    epd2.show();
  }
  void drawPixel(int16_t x, int16_t y, uint16_t c) override {
    if (x < 0 || y < 0 || x >= 200 || y >= H) return;
    uint8_t &byte = _buffer[25 * y + x / 8];
    if (c == GxEPD_WHITE) byte |= 0x80 >> (x % 8);
    else byte &= ~(0x80 >> (x % 8));
  }
};
