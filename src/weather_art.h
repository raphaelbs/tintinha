// Weather reading to the left of the Quintal artwork. Included by ui.cpp.
#pragma once

namespace weatherArt {
using weather::Period;
using weather::Sky;
static_assert(S_WX_WIND - S_WX_CLEAR + 1 == (int)Sky::Count - 1);
static_assert(S_NIGHT - S_MORNING == (int)Period::Night);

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
