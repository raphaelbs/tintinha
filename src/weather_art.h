// Included only by ui.cpp. Keep the sky above the right hand, the weather
// reading to the left and everything above the meeting text at y=148.
#pragma once

namespace weatherArt {
using weather::Period;
using weather::Sky;
static_assert(S_WX_WIND - S_WX_CLEAR + 1 == (int)Sky::Count - 1);
static_assert(S_NIGHT - S_MORNING == (int)Period::Night);

static void cloud(int x, int y, bool dark = false) {
  // Three overlapping lobes with a single outline and a flat base.
  for (int inset = 0; inset <= (dark ? 0 : 2); inset += 2) {
    uint16_t c = inset ? WHT : BLK;
    display.fillCircle(x - 12, y - 7, 8 - inset, c);
    display.fillCircle(x - 1, y - 11, 11 - inset, c);
    display.fillCircle(x + 12, y - 8, 9 - inset, c);
    display.fillRect(x - 12, y - 9, 25, 11 - inset, c);
  }
  if (dark) display.drawCircleHelper(x - 1, y - 11, 8, 1, WHT);
}

static void sun(int x, int y, bool rising) {
  for (int i = 0; i < 12; ++i) {
    const float angle = i * PI / 6;
    const float c = cosf(angle), s = sinf(angle);
    if (rising && s > 0.1f) continue;
    thick(x + lroundf(15 * c), y + lroundf(15 * s),
          x + lroundf(19 * c), y + lroundf(19 * s), BLK);
  }
  display.fillCircle(x, y, 11, BLK);
  display.fillCircle(x, y, 8, WHT);
  if (rising) {
    display.fillRect(x - 13, y + 1, 27, 12, WHT);
    display.fillRect(x - 23, y + 1, 47, 2, BLK);
    display.drawFastHLine(x - 15, y + 6, 31, BLK);
    display.drawFastHLine(x - 6, y + 10, 13, BLK);
  }
}

static void moon(int x, int y) {
  display.fillCircle(x, y, 11, BLK);
  display.fillCircle(x + 5, y - 4, 10, WHT);
  sparkle(x + 16, y - 3);
  display.fillCircle(x - 17, y + 1, 1, BLK);
}

static void flake(int x, int y) {
  display.drawFastVLine(x, y - 5, 11, BLK);
  display.drawLine(x - 4, y - 2, x + 4, y + 2, BLK);
  display.drawLine(x - 4, y + 2, x + 4, y - 2, BLK);
  display.fillCircle(x, y, 1, BLK);
}

static void umbrella(bool storm) {
  constexpr int x = 156, y = 86;
  thick(x, y - 36, x, y - 31, BLK);
  halfDisc(x, y, 32, BLK);
  // A striped fabric canopy with three scallops along its edge.
  for (int dy = 0; dy < 30; ++dy) {
    int r = (int)sqrtf(900 - dy * dy);
    if (storm) {
      for (int side : {-1, 1}) display.drawFastHLine(x + side * r / 2, y - dy, 2, WHT);
    } else {
      display.drawFastHLine(x - r / 2, y - dy, r + 1, WHT);
    }
  }
  for (int dx : {-21, 0, 21}) {
    halfDisc(x + dx, y + 7, 12, BLK);
    halfDisc(x + dx, y + 7, 10, WHT);
  }
  display.fillRect(x - 34, y + 1, 69, 7, WHT);
  thick(x, y - 3, x, 122, BLK);
  for (int r : {5, 6}) display.drawCircleHelper(x + 5, 122, r, 4 | 8, BLK);
  display.fillRect(x + 10, 119, 2, 4, BLK);
  display.fillCircle(x, 121, 3, BLK);
}

static void sky(Period period, Sky kind) {
  const bool night = period == Period::Night;
  const bool morning = period == Period::Morning;
  const bool storm = kind == Sky::Storm;
  const bool wet = kind == Sky::Rain || storm;
  if (night) {
    moon(wet ? 132 : 150, wet ? 36 : 42);
    sparkle(wet ? 116 : 132, 32);
    display.fillCircle(187, 29, 1, BLK);
  }
  if (kind == Sky::Unknown) return;
  if (!night && (kind == Sky::Clear || kind == Sky::PartlyCloudy || kind == Sky::Wind))
    sun(163, morning ? 56 : 46, morning);
  switch (kind) {
    case Sky::Clear:
      if (night) { sparkle(182, 77); sparkle(151, 65); }
      else {
        for (int x : {156, 180}) {
          int y = x == 156 ? 86 : 75;
          display.drawLine(x - 7, y, x - 2, y + 2, BLK);
          display.drawLine(x - 2, y + 2, x, y + 5, BLK);
          display.drawLine(x, y + 5, x + 2, y + 2, BLK);
          display.drawLine(x + 2, y + 2, x + 7, y, BLK);
        }
      }
      break;
    case Sky::PartlyCloudy: cloud(173, 70); break;
    case Sky::Cloudy:
      cloud(174, night ? 72 : 53, true);
      cloud(156, night ? 82 : 66);
      break;
    case Sky::Fog:
      if (!night) sun(163, 51, true);
      for (int i = 0; i < 4; ++i) {
        const int x = 140 + i % 2 * 6;
        display.fillRoundRect(x, 63 + i * 6, 34, 3, 1, BLK);
        display.fillRoundRect(x + 38, 63 + i * 6, 11, 3, 1, BLK);
      }
      break;
    case Sky::Drizzle:
    case Sky::Snow:
      cloud(170, night ? 71 : 52);
      for (int i = 0; i < 6; ++i) {
        const int x = 153 + (i % 3) * 17 + (i / 3) * 3;
        const int y = 79 + (i / 3) * 23 + (i % 2) * 8;
        if (kind == Sky::Snow) flake(x, y);
        else display.drawLine(x, y, x - 2, y + 4, BLK);
      }
      break;
    case Sky::Rain:
    case Sky::Storm:
      cloud(174, 48, storm);
      for (int x : {174, 186, 195})
        for (int y = (x == 195 ? 61 : 92) + x % 7; y <= 130; y += 19) {
          display.drawLine(x, y, x - 4, y + 8, BLK);
          display.drawLine(x + 1, y, x - 3, y + 8, BLK);
        }
      if (storm) {
        const int x = night ? 103 : 139;
        display.fillTriangle(x, 25, x - 10, 43, x + 4, 39, BLK);
        display.fillTriangle(x - 4, 39, x + 7, 37, x - 9, 55, BLK);
      }
      umbrella(storm);
      // Separate the two black silhouettes at the left edge of the canopy.
      display.fillCircle(112, 102, 34, WHT);
      display.fillTriangle(112, 40, 82, 84, 142, 84, WHT);
      break;
    case Sky::Wind:
      for (int i = 0; i < 3; ++i) {
        const int x = 175 + (i == 1 ? 12 : 0), y = 80 + i * 13;
        display.fillRect(145 + i * 3, y, x - 144 - i * 3, 2, BLK);
        for (int r : {4, 5}) display.drawCircleHelper(x, y - 4, r, 1 | 2 | 4, BLK);
      }
      break;
    default: break;
  }
}

static void prop(Period time) {
  if (time == Period::Morning) {
    // Coffee, handle and two wisps of steam.
    display.fillCircle(64, 119, 6, BLK);
    display.fillCircle(64, 119, 3, WHT);
    display.fillRoundRect(65, 110, 20, 19, 5, BLK);
    display.fillRoundRect(67, 112, 16, 14, 4, WHT);
    display.fillRect(66, 110, 18, 4, BLK);
    for (int x : {69, 76}) {
      display.drawLine(x, 106, x + 2, 102, BLK);
      display.drawLine(x + 2, 102, x, 98, BLK);
      display.drawLine(x, 98, x + 2, 94, BLK);
    }
  } else if (time == Period::Afternoon) {
    // Daisy held at the end of the left arm.
    display.fillRect(69, 104, 2, 25, BLK);
    display.fillTriangle(70, 116, 60, 110, 63, 116, BLK);
    for (int i = 0; i < 6; ++i)
      display.fillCircle(70 + lroundf(6 * cosf(i * PI / 3)), 100 + lroundf(6 * sinf(i * PI / 3)), 4, BLK);
    display.fillCircle(70, 100, 4, WHT);
    display.fillCircle(70, 100, 2, BLK);
  } else {
    // A little lantern hanging from the hand.
    display.drawCircle(70, 125, 4, BLK);
    display.fillRoundRect(63, 126, 15, 15, 3, BLK);
    display.fillRect(65, 129, 11, 9, WHT);
    display.fillTriangle(70, 130, 68, 136, 72, 136, BLK);
    for (int x : {60, 80}) display.drawFastHLine(x - 1, 133, 3, BLK);
  }
}

static void dress(const View &v, int cx, int cy) {
  Sky kind = v.conditions.sky;
  if (kind == Sky::Clear && v.period == Period::Afternoon && v.mood != Mood::Sleep)
    drawCostume(C_SUNGLASSES, cx, cy);
  if (kind == Sky::Wind || kind == Sky::Snow) {
    const bool wind = kind == Sky::Wind;
    int y = wind ? 113 : 129;
    display.fillTriangle(cx + 14, 127, 180, y, 180, y + 9, BLK);
    display.drawLine(cx + 26, 127, 175, y + 4, WHT);
    display.fillRoundRect(cx - 24, 123, 49, 10, 4, BLK);
    display.fillRoundRect(cx - 22, 125, 45, 6, 3, WHT);
    for (int x = cx - 18; x < cx + 22; x += 8) display.drawFastVLine(x, 125, 6, BLK);
  }
  if (kind == Sky::Drizzle) {
    display.fillCircle(cx, 47, 3, BLK);
    halfDisc(cx, 63, 14, WHT);
    for (int r : {13, 14}) display.drawCircleHelper(cx, 63, r, 1 | 2, BLK);
    display.fillRoundRect(cx - 21, 61, 43, 6, 3, BLK);
    display.fillRect(cx - 17, 63, 35, 2, WHT);
  }
  prop(v.period);
}

static void reading(const weather::Conditions &c) {
  constexpr int x = 30;
  textColor(BLK);
  char temp[12];
  snprintf(temp, sizeof temp, "%d°C", (int)c.celsius);
  fitFont(temp, Font::Large, Font::Bold, 56);
  at(x - textWidth(temp) / 2, 96);
  put(temp);
  useFont(Font::Compact);
  String name = tr((Str)(S_WX_CLEAR + (int)c.sky - 1));
  int y = 110;
  const int split = name.indexOf(' ', 0);
  if (textWidth(name.c_str()) > 56 && split > 0) {
    const String top = name.substring(0, split);
    at(x - textWidth(top.c_str()) / 2, y);
    put(top);
    y += 11;
    name = name.substring(split + 1, name.length());
  }
  name = fit(name.c_str(), 56);
  at(x - textWidth(name.c_str()) / 2, y);
  put(name);
  u8g.setFont(u8g2_font_micro_tr);
  u8g.setFontMode(1);
  u8g.drawUTF8(x - u8g.getUTF8Width("Open-Meteo") / 2, y + 12, "Open-Meteo");
}
}  // namespace weatherArt
