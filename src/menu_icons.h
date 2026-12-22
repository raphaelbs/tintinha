#pragma once
// Glyphs for the selected drop on a 28-unit grid.
#include <Adafruit_GFX.h>
#include "i18n.h"

class MenuIcon {
  Adafruit_GFX &g;
  int cx, cy, s;
  uint16_t ink, paper;

  void dot(int x, int y, int r, bool clear = false) const {
    g.fillCircle(cx + x * s, cy + y * s, r * s, clear ? paper : ink);
  }
  void box(int x, int y, int w, int h, int r = 0, bool clear = false) const {
    g.fillRoundRect(cx + x * s, cy + y * s, w * s, h * s, r * s, clear ? paper : ink);
  }
  void line(int x, int y, int u, int v) const {
    const int steps = max(1, max(abs(u - x), abs(v - y)) * s);
    for (int i = 0; i <= steps; i++)
      g.fillCircle(cx + x * s + i * (u - x) * s / steps,
                   cy + y * s + i * (v - y) * s / steps, s, ink);
  }
  void triangle(int x, int y, int u, int v, int a, int b) const {
    g.fillTriangle(cx + x * s, cy + y * s, cx + u * s, cy + v * s,
                   cx + a * s, cy + b * s, ink);
  }

 public:
  MenuIcon(Adafruit_GFX &panel, int x, int y, int scale, uint16_t fg, uint16_t bg)
      : g(panel), cx(x), cy(y), s(scale), ink(fg), paper(bg) {}

  void draw(Str id) const {
    switch (id) {
      case S_MEETINGS:  // calendar
        box(-11, -9, 23, 21, 4);
        box(-9, -3, 19, 13, 2, true);
        for (int x : {-6, 6}) {
          box(x - 2, -10, 5, 5, 2, true);
          box(x - 1, -12, 3, 6, 1);
        }
        for (int y : {-1, 4})
          for (int x : {-6, -1, 4}) box(x, y, 3, 3);
        break;
      case S_WIFI:  // three arcs above a dot
        for (int r : {19, 13, 7}) {
          const int outer = r * s, inner = outer - 3 * s;
          for (int y = 1; y <= outer; y++) {
            for (int x = -y; x <= y; x++) {
              const int d = x * x + y * y;
              if (d <= outer * outer && d > inner * inner)
                g.drawPixel(cx + x, cy + 9 * s - y, ink);
            }
          }
        }
        dot(0, 9, 2);
        break;
      case S_SETTINGS:
        for (int d : {-1, 1}) {
          box(-2, 10 * d - 2, 5, 5, 1);
          box(10 * d - 2, -2, 5, 5, 1);
          for (int e : {-1, 1}) dot(7 * d, 7 * e, 3);
        }
        dot(0, 0, 10);
        dot(0, 0, 5, true);
        break;
      case S_INFO:
        dot(0, 0, 12);
        dot(0, 0, 10, true);
        dot(0, -5, 2);
        box(-1, -1, 3, 8, 1);
        break;
      case S_BATTERY:
        box(-12, -7, 23, 15, 3);
        box(-10, -5, 19, 11, 1, true);
        box(11, -2, 2, 5, 1);
        box(-8, -3, 12, 7, 1);
        break;
      case S_EXIT:
        box(-11, -11, 16, 23, 3);
        box(-8, -8, 10, 17, 1, true);
        box(2, -6, 4, 13, 0, true);
        line(-3, 0, 12, 0);
        line(6, -6, 12, 0);
        line(6, 6, 12, 0);
        break;
      case S_GROUP_SYNC:
        dot(0, 0, 12);
        dot(0, 0, 10, true);
        line(0, -6, 0, 0);
        line(0, 0, 5, 3);
        break;
      case S_GROUP_WHICH:
        for (int y : {-7, 0, 7}) {
          line(-11, y, -9, y + 2);
          line(-9, y + 2, -5, y - 2);
          line(0, y, 11, y);
        }
        break;
      case S_REMINDERS:
        dot(0, -10, 2);
        dot(0, -2, 8);
        box(-8, -2, 17, 9);
        box(-11, 5, 23, 3, 1);
        dot(0, 10, 2);
        break;
      case S_TONES:
        box(-6, -7, 3, 16);
        box(8, -10, 3, 16);
        triangle(-6, -8, 10, -12, 10, -6);
        triangle(-6, -8, 10, -6, -6, -2);
        dot(-8, 8, 4);
        dot(6, 5, 4);
        break;
      case S_GROUP_SCREEN:
        box(-12, -10, 25, 18, 3);
        box(-10, -8, 21, 14, 1, true);
        box(-2, 8, 5, 3);
        box(-7, 10, 15, 2, 1);
        line(-5, 0, -1, -4);
        line(-2, 2, 3, -3);
        break;
      case S_UPDATES:
        box(-11, 4, 23, 8, 3);
        box(-8, 3, 17, 6, 1, true);
        line(0, -11, 0, 4);
        line(-6, -2, 0, 4);
        line(6, -2, 0, 4);
        break;
      case S_WEATHER:  // sun behind a cloud
        for (int d : {-1, 1}) {
          line(5 + 6 * d, -5, 5 + 8 * d, -5);
          line(5, -5 + 6 * d, 5, -5 + 8 * d);
          line(5 + 5 * d, -10, 5 + 6 * d, -11);
        }
        dot(5, -5, 4);
        dot(-2, 3, 8, true);
        dot(-2, 3, 6);
        dot(-8, 6, 4);
        dot(5, 6, 4);
        box(-8, 5, 14, 6);
        break;
      case S_W_BACK:
        box(-5, -6, 16, 17, 7);
        box(-6, -3, 14, 11, 5, true);
        box(-7, -3, 9, 15, 0, true);
        triangle(-12, -5, -3, -12, -3, 2);
        break;
      default: break;
    }
  }
};

// The little hollow drops use native 11-pixel glyphs. Shrinking the large
// symbols would either lose a stroke or merge it with the drop's rim.
static void drawSmallIcon(Adafruit_GFX &panel, Str label, int cx, int cy, uint16_t ink) {
  static constexpr struct { Str id; uint16_t rows[11]; } glyphs[] = {
    {S_MEETINGS,    {0x104,0x3fe,0x505,0x401,0x7ff,0x401,0x58d,0x401,0x58d,0x401,0x3fe}},
    {S_WIFI,        {0x000,0x0f8,0x306,0x401,0x0f8,0x104,0x020,0x050,0x000,0x020,0x000}},
    {S_SETTINGS,    {0x070,0x272,0x3fe,0x18c,0x707,0x707,0x707,0x18c,0x3fe,0x272,0x070}},
    {S_INFO,        {0x0f8,0x104,0x222,0x401,0x461,0x421,0x421,0x421,0x272,0x104,0x0f8}},
    {S_BATTERY,     {0x000,0x000,0x3fc,0x402,0x5e3,0x5e3,0x5e3,0x402,0x3fc,0x000,0x000}},
    {S_EXIT,        {0x3f0,0x210,0x200,0x208,0x204,0x27e,0x204,0x208,0x200,0x210,0x3f0}},
    {S_GROUP_SYNC,  {0x0f8,0x104,0x222,0x421,0x421,0x421,0x411,0x409,0x202,0x104,0x0f8}},
    {S_GROUP_WHICH, {0x100,0x27e,0x000,0x080,0x53f,0x200,0x000,0x080,0x53e,0x200,0x000}},
    {S_REMINDERS,   {0x020,0x070,0x0f8,0x1fc,0x1fc,0x1fc,0x1fc,0x3fe,0x000,0x070,0x020}},
    {S_TONES,       {0x006,0x07e,0x0e6,0x086,0x086,0x086,0x08e,0x39e,0x78c,0x780,0x300}},
    {S_GROUP_SCREEN,{0x000,0x3fe,0x401,0x421,0x449,0x411,0x401,0x3fe,0x020,0x0f8,0x000}},
    {S_UPDATES,     {0x020,0x020,0x020,0x020,0x124,0x0a8,0x070,0x020,0x202,0x202,0x3fe}},
    {S_WEATHER,     {0x008,0x042,0x018,0x03d,0x0d8,0x1e0,0x3f4,0x7fe,0x7fe,0x3fc,0x000}},
    {S_W_BACK,      {0x000,0x080,0x180,0x3fc,0x182,0x081,0x001,0x001,0x002,0x07c,0x000}},
  };
  for (const auto &glyph : glyphs) {
    if (glyph.id != label) continue;
    for (int y = 0; y < 11; ++y)
      for (int x = 0; x < 11; ++x)
        if (glyph.rows[y] & (0x400 >> x)) panel.drawPixel(cx - 5 + x, cy - 5 + y, ink);
    return;
  }
}
