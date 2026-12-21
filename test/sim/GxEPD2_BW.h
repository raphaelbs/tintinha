#pragma once
#include <Adafruit_GFX.h>

// Adafruit GFX and the U8g2 fonts do the real drawing. Replace only the panel:
// it retains its pixels through sleep and applies the two masks from fastScan.
constexpr uint16_t GxEPD_BLACK = 0, GxEPD_WHITE = 0xffff;
struct GxEPD2_154_D67 {
  static constexpr int HEIGHT = 200;
  bool _init_display_done = false, _power_is_on = false;
  uint8_t command = 0;
  GxEPD2_154_D67(int, int, int, int) {}
  void _waitWhileBusy(const char *, int) {}
  void _writeCommand(uint8_t c) { command = c; }
  void _writeData(uint8_t) {}
  void _writeData(const uint8_t *data, uint16_t size) {
    auto &panel = sim::board.panel;
    if (command != 0x24 && command != 0x26) return;
    assert(size == panel.size());
    for (int i = 0; i < size; i++) {
      if (command == 0x26) panel[i] &= ~data[i];
      else panel[i] |= data[i];
    }
    if (command == 0x24) sim::board.frames.push_back(panel);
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
    // A wrong previous-frame assumption in renderSwap would leave stale pixels.
    assert(memcmp(_buffer, sim::board.panel.data(), sizeof _buffer) == 0);
  }
  void display(bool) {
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
