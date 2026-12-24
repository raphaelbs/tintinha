// Status illustrations and agenda. Included by ui.cpp after the text helpers.
#pragma once
static_assert(S_WX_WIND - S_WX_CLEAR + 1 == (int)weather::Sky::Count - 1);
static_assert(S_NIGHT - S_MORNING == (int)weather::Period::Night);

static void centeredAt(const char *text, int x, int baseline, int width, Font font) {
  useFont(font);
  const String line = fit(text, width);
  at(x - int(textWidth(line.c_str())) / 2, baseline);
  put(line);
}

static int bubbleTop(const View &v) { return v.featured() ? 5 : 20; }

// Asleep under the calendar, she barely mumbles. A reminder during inactive
// hours wakes her up, so she speaks as in any other sync.
static bool sleepySync(const View &v) { return uiSyncing && v.mood == Mood::Sleep; }

// The outlined balloon Tintinha talks from, with its tail towards her.
static void plainBubble(const char *text, int y) {
  const int bottom = y + 23;
  display.drawRoundRect(3, y, 72, 24, 7, BLK);
  display.drawFastHLine(57, bottom, 9, WHT);
  display.drawLine(56, bottom, 72, bottom + 14, BLK);
  display.drawLine(66, bottom, 72, bottom + 14, BLK);
  textColor(BLK);
  fitFont(text, Font::Small, Font::Compact, 62);
  centeredAt(text, 39, y + 16, 65, curFont);
}

static void speechBubble(const View &v) {
  const bool reminder = v.reminders.start != 0;
  const bool waking = sleepySync(v);
  const bool notice = !waking && (uiSyncing || reminder);
  const int y = bubbleTop(v);
  const int bottom = y + (uiSyncing && !waking ? 27 : 24) - 1;
  if (notice) {
    display.fillRoundRect(3, y, 72, bottom - y + 1, 7, BLK);
    display.fillTriangle(56, bottom - 1, 66, bottom - 1, 72, bottom + 14, BLK);
    textColor(WHT);
  }

  // A sync owns the balloon while the radio is busy. The calendar below it
  // remains visible and the current reminder returns after the sync.
  if (waking) {
    plainBubble("...?", y);
  } else if (uiSyncing) {
    // The animated icon clears through x=27. Reserve x=28 onward for text.
    drawSyncIcon(17, y + 12, false, WHT);
    centeredAt(tr(S_SYNC_FIRST), 48, y + 11, 40, Font::CompactBold);
    centeredAt(tr(S_SYNC_LAST), 48, y + (langIsCjk() ? 24 : 22), 40, Font::CompactBold);
  } else if (reminder) {
    char label[24];
    if (cfg.countdown) snprintf(label, sizeof label, tr(S_MINUTES), int(v.reminders.minutesLeft(v.now)));
    else snprintf(label, sizeof label, "%d/%d", v.reminders.step, cfg.reminders.count);
    display.fillCircle(15, y + 10, 5, WHT);
    display.fillRect(10, y + 11, 11, 4, WHT);
    display.fillRect(9, y + 14, 13, 2, WHT);
    display.fillRect(14, y + 17, 3, 2, WHT);
    display.fillRect(14, y + 3, 3, 3, WHT);
    fitFont(label, Font::MenuBold, Font::CompactBold, 50);
    centeredAt(label, 48, y + 17, 50, curFont);
  } else {
    const bool greet = cfg.weatherEnabled && (v.mood == Mood::Normal || v.mood == Mood::Happy);
    const Str message = greet ? Str(S_MORNING + int(v.period)) : Str(S_MOOD_NORMAL + int(v.mood));
    plainBubble(tr(message), y);
  }
  textColor(BLK);
}

static void drawWeather(const weather::Conditions &c, bool idle) {
  if (!c.known()) return;
  char temp[12];
  snprintf(temp, sizeof temp, "%d°C", int(c.celsius));
  fitFont(temp, idle ? Font::Large : Font::Bold, Font::MenuBold, 60);
  centeredAt(temp, 36, idle ? 87 : 52, 60, curFont);
  const char *name = tr(Str(S_WX_CLEAR + int(c.sky) - 1));
  centeredAt(name, 37, idle ? 102 : 64, 69, Font::Compact);
}

static void drawAvailability(const View &v, const Event &e) {
  char time[8];
  fmtTime(v.cur ? e.e : e.s, time, sizeof time);
  if (!v.cur) {
    fitFont(tr(S_FREE_UNTIL), Font::MenuBold, Font::CompactBold, 68);
    centeredAt(tr(S_FREE_UNTIL), 38, 91, 68, curFont);
    centeredAt(time, 38, 117, 68, Font::Large);
    return;
  }
  display.fillRoundRect(3, 78, 70, 42, 6, BLK);
  textColor(WHT);
  centeredAt(tr(S_BUSY), 38, 93, 64, Font::CompactBold);
  useFont(Font::Compact);
  const char *until = tr(S_END_AT);
  const int x = max(27, 11 + int(textWidth(until)));
  at(8, 111);
  put(until);
  fitFont(time, Font::Bold, Font::MenuBold, 70 - x);
  if (textWidth(time) > 70 - x) useFont(Font::CompactBold);
  at(x, 111);
  put(time);
  textColor(BLK);
}

// One hour behind, four ahead. At the exact four-hour boundary the event
// starts on the last pixel, so the arrow indicates that it continues off-screen.
static void drawTimeline(const View &v, const Event &e) {
  using namespace timeline;
  constexpr int axis = 180, pin = x(0);
  const int minute = int(v.now / 60 % 1440) + st.tz;
  for (int i = left; i < pin; i += 3) display.drawPixel(i, axis, BLK);
  display.drawFastHLine(pin, axis, right - pin + 1, BLK);
  for (int delta = -past; delta <= ahead; ++delta) {
    const int local = (minute + delta + 1440) % 1440;
    if (local % 15) continue;
    const int tick = x(delta);
    const int h = local % 60 == 0 ? 4 : local % 30 == 0 ? 2 : 1;
    display.drawFastVLine(tick, axis - h, 2 * h + 1, BLK);
    if (local % 60 == 0) {
      char hour[12];
      snprintf(hour, sizeof hour, "%d%s", local / 60, tr(S_HOUR_UNIT));
      useFont(Font::Compact);
      const int w = textWidth(hour);
      at(constrain(tick - w / 2, 4, 196 - w), 196);
      put(hour);
    }
  }
  blocks(v, e, [](int pos, int width, Kind kind, bool clipped) {
    const int radius = min(2, width / 2);
    if (kind == Kind::Past) {
      display.fillRect(pos, axis - 3, width, 7, WHT);
      dither(pos, axis - 3, width, 7);
    } else if (kind == Kind::Featured) {
      if (clipped) display.fillTriangle(right - 1, axis - 5, right - 1, axis + 5, right + 4, axis, BLK);
      if (pos < right) display.fillRoundRect(pos, axis - 5, width, 11, radius, BLK);
    } else {
      display.fillRoundRect(pos, axis - 4, width, 9, radius, WHT);
      display.drawRoundRect(pos, axis - 4, width, 9, radius, BLK);
    }
  });
  display.drawFastVLine(pin, axis - 7, 14, BLK);
  if (v.cur) display.drawFastVLine(pin, axis - 3, 7, WHT);
  // Eleven-pixel ink drop with a glint on its left edge.
  static constexpr uint8_t marker[] = {0x04,0x00, 0x0e,0x00, 0x1f,0x00, 0x3f,0x80,
                                       0x67,0xc0, 0x4f,0xc0, 0xff,0xe0, 0xff,0xe0,
                                       0x7f,0xc0, 0x3f,0x80, 0x0e,0x00};
  display.drawBitmap(pin - 5, 164, marker, 11, 11, BLK);
}

// Keep a short title on one line. For longer ones, choose the most balanced
// word boundary that fits. The UTF-8 wrapper also handles unbroken titles.
static void drawAgendaTitle(const char *text) {
  constexpr int room = 146;
  fitFont(text, Font::MenuBold, Font::Small, room);
  if (textWidth(text) <= room) {
    at(7, 154);
    put(text);
    return;
  }
  useFont(Font::CompactBold);
  if (textWidth(text) <= room) {
    at(7, 153);
    put(text);
    return;
  }
  const String name(text);
  int split = -1, best = room + 1;
  for (int i = 1; i + 1 < int(name.length()); ++i) {
    if (name[i] != ' ') continue;
    const int a = textWidth(name.substring(0, i).c_str());
    const int b = textWidth(name.substring(i + 1, name.length()).c_str());
    if (max(a, b) <= room && abs(a - b) < best) {
      best = abs(a - b);
      split = i;
    }
  }
  if (split < 0) {
    printWrapped(text, 7, 147, room, 12, 2);
  } else {
    at(7, 147);
    put(name.substring(0, split));
    at(7, 159);
    put(name.substring(split + 1, name.length()));
  }
}

static void drawAgenda(const View &v, const Event &e) {
  drawAvailability(v, e);
  if (cfg.showTitles) drawAgendaTitle(eventTitle(e));
  else {
    char start[8], end[8], period[32];
    fmtTime(e.s, start, sizeof start);
    fmtTime(e.e, end, sizeof end);
    snprintf(period, sizeof period, tr(S_TIME_RANGE), start, end);
    drawAgendaTitle(period);
  }

  const uint32_t minutes = (e.e - e.s + 59) / 60;
  char number[12];
  snprintf(number, sizeof number, "%u", unsigned(minutes));
  display.drawRoundRect(161, 136, 32, 26, 5, BLK);
  fitFont(number, Font::MenuBold, Font::Compact, 30);
  centeredAt(number, 177, 149, 30, curFont);
  centeredAt(tr(S_MIN_UNIT), 177, 159, 30, Font::Compact);
  drawTimeline(v, e);
}

static void drawPetView(const View &v) {
  display.fillScreen(WHT);
  const int power = drawPower(3);
  textColor(BLK);
  useFont(Font::Compact);
  if (v.wifiDown) {  // looks like a button, since Ploc now opens the Wi-Fi setup
    useFont(Font::CompactBold);
    const char *label = tr(S_WIFI);
    display.fillRoundRect(78, 0, keyArtWidth(1) + textWidth(label) + 16, 16, 5, BLK);
    drawKeyArt(1, 84, 2, WHT);
    textColor(WHT);
    at(84 + keyArtWidth(1) + 4, 12);
    put(label);
    textColor(BLK);
  } else if (v.stale || v.lowBatt) {
    const String warning = String("! ") + tr(v.stale ? S_OFFLINE : S_LOW_BATT);
    at(78, 11);
    put(fit(warning.c_str(), power - 81));
  }
  const Event *event = v.featured();
  const auto &scene = quintal::picture(v);
  const auto &art = uiSyncing ? *scene.sync : scene;
  const int x = (event ? 76 : 73) + (118 - art.width) / 2;
  const int y = (event ? 72 : 90) - art.height / 2;
  display.drawBitmap(x, y, art.bits, art.width, art.height, BLK);
  static_assert(quintal::holiday_flag.sync->width == quintal::holiday_flag.width &&
                quintal::holiday_flag.sync->height == quintal::holiday_flag.height,
                "The flag goes on both drawings");
  if (v.mood == Mood::Holiday && v.holiday.costume == C_FLAG) drawFlag(x + 58, y + 10);
  speechBubble(v);
  drawWeather(v.conditions, !event);
  if (event) drawAgenda(v, *event);
  else {
    centeredAt(tr(S_FREE), 100, 181, 186, Font::Large);
    if (v.mood == Mood::Holiday && v.holiday.name)
      centeredAt(v.holiday.name, 100, 196, 188, Font::Compact);
  }
}
