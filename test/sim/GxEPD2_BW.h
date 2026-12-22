#pragma once
#include <Adafruit_GFX.h>

// Adafruit GFX and the U8g2 fonts do the real drawing. Replace only the panel:
// it retains its pixels through sleep and applies the two masks from fastScan.
constexpr uint16_t GxEPD_BLACK = 0, GxEPD_WHITE = 0xffff;
struct GxEPD2_154_D67 {
  static constexpr int HEIGHT = 200;
  bool _init_display_done = false, _power_is_on = false;
  uint8_t command = 0;
  bool motion = false, driving = false;
  sim::Frame black{};
  unsigned char remaining[40000]{};
  void (*busy)(const void *) = nullptr;
  GxEPD2_154_D67(int, int, int, int) {}
  void setBusyCallback(void (*f)(const void *)) { busy = f; }
  void _waitWhileBusy(const char *, int) {
    if (command != 0x20) return;
    if (!busy) return delay(sim::board.scanMs);
    for (uint32_t i = 0; i < sim::board.scanMs; i++) busy(nullptr);
  }
  void _writeCommand(uint8_t c) {
    assert(c != 0x30);  // never program waveform memory
    command = c;
  }
  void _writeData(uint8_t) {}
  void _writeData(const uint8_t *data, uint16_t size) {
    auto &panel = sim::board.panel;
    if (command == 0x32) {
      assert(!driving && size == 153 && data[1] == 0 && data[37] == 0);
      motion = data[60] == 0;
      assert(data[67] == 1 && data[68] == (motion ? 0 : 1));
      return;
    }
    if (command != 0x24 && command != 0x26) return;
    assert(size == panel.size());
    if (command == 0x26) { memcpy(black.data(), data, size); return; }
    bool any = false;
    for (int i = 0; i < size; i++) {
      assert(!(black[i] & data[i]));
      const uint8_t target = (panel[i] & ~black[i]) | data[i];
      if (motion) {
        // Independent scalar oracle for the firmware's packed counters.
        const uint8_t drive = black[i] | data[i];
        any |= drive;
        for (int b = 0; b < 8; b++) {
          uint8_t &left = remaining[i * 8 + b];
          if ((target ^ panel[i]) & (1 << b)) left = 8;
          assert((left > 0) == ((drive & (1 << b)) != 0));
          if (left) left--;
        }
      }
      panel[i] = target;
    }
    if (motion && any) {
      driving = true;
      sim::board.scans.push_back(panel);
      return;
    }
    if (motion) {
      assert(driving);
      driving = false;
      sim::board.holds.push_back(sim::board.scans.size());
    }
    sim::board.frames.push_back(panel);
  }
};

template <typename Driver, int H>
struct GxEPD2_BW : Adafruit_GFX {
  Driver epd2;
  uint8_t _buffer[200 * H / 8]{};
  GxEPD2_BW(Driver driver) : Adafruit_GFX(200, H), epd2(driver) {}
  void setFullWindow() {}
  void init(int, bool, int, bool) {}
  void hibernate() {
    assert(!epd2.driving && !epd2.busy);
    // A wrong previous-frame assumption in renderSwap would leave stale pixels.
    assert(memcmp(_buffer, sim::board.panel.data(), sizeof _buffer) == 0);
  }
  void display(bool) {
    assert(!epd2.driving);
    sim::board.fullRefreshes++;
    memcpy(sim::board.panel.data(), _buffer, sizeof _buffer);
    sim::board.frames.push_back(sim::board.panel);
  }
  void drawPixel(int16_t x, int16_t y, uint16_t c) override {
    if (x < 0 || y < 0 || x >= 200 || y >= H) return;
    uint8_t &byte = _buffer[25 * y + x / 8];
    if (c == GxEPD_WHITE) byte |= 0x80 >> (x % 8);
    else byte &= ~(0x80 >> (x % 8));
  }
};
