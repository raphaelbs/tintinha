// On-device menu, opened by waking the badge with PWR.
//
//   PWR (bottom) short = down      PWR long = up
//   BOOT (top)   short = select    BOOT long = back
//
// Closes by itself after MENU_TIMEOUT_S without a key.
#include <driver/gpio.h>
#include <esp_sleep.h>
#include "app.h"

enum class Key { None, Down, Up, Select, Back };

static bool dirty = false;  // settings or meeting choices changed

// Waiting for a key: light sleep, woken by a button (GPIO wake-up) or the timeout,
// instead of polling. Same idea as InkBoy's menu_idle.c. Not while a computer is
// connected: light sleep drops the USB serial link.
static void idleUntilKey(uint32_t ms) {
  if (ms == 0) return;
  if (Serial.isPlugged()) {
    delay(min<uint32_t>(ms, 10));
    return;
  }
  for (int pin : {PIN_BTN_BOOT, PIN_BTN_PWR}) gpio_wakeup_enable((gpio_num_t)pin, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_light_sleep_start();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  for (int pin : {PIN_BTN_BOOT, PIN_BTN_PWR}) gpio_wakeup_disable((gpio_num_t)pin);
}

// The e-paper driver polls this during a moving carousel. Keep a debounced
// press even if the user releases the button before the last scan ends.
static int pressedPin = -1;
static uint32_t pressedAt = 0, releasedAt = 0;
static bool latched = false, released = false;

bool pollMenuPress() {
  if (latched) {
    if (!released && digitalRead(pressedPin) != LOW) {
      released = true;
      releasedAt = millis();
    }
    return true;
  }
  if (pressedPin < 0) {
    for (int pin : {PIN_BTN_BOOT, PIN_BTN_PWR}) {
      if (digitalRead(pin) != LOW) continue;
      pressedPin = pin;
      pressedAt = millis();
      break;
    }
  } else if (digitalRead(pressedPin) != LOW) {
    pressedPin = -1;
  } else if (millis() - pressedAt >= 20) {
    latched = true;
  }
  return latched;
}

static Key takePress() {
  const int pin = pressedPin;
  while (!released && digitalRead(pin) == LOW) delay(5);
  const uint32_t end = released ? releasedAt : millis();
  const bool longPress = end - pressedAt >= LONG_PRESS_MS + 20;
  pressedPin = -1;
  latched = released = false;
  while (millis() - end < 30) delay(5);
  if (pin == PIN_BTN_PWR) return longPress ? Key::Up : Key::Down;
  return longPress ? Key::Back : Key::Select;
}

static Key waitKey(uint32_t limit = MENU_TIMEOUT_S * 1000u) {
  if (pollMenuPress()) return takePress();
  const uint32_t t0 = millis();
  uint32_t checkAt = min(limit, menuAlertDelayMs());
  while (millis() - t0 < limit) {
    if (pollMenuPress()) return takePress();
    if (pressedPin >= 0) { delay(5); continue; }
    const uint32_t spent = millis() - t0;
    if (spent < checkAt) idleUntilKey(checkAt - spent);
    else if (spent < limit) checkAt = spent + min(limit - spent, menuAlertDelayMs());
  }
  pressedPin = -1;
  return Key::None;
}

void waitRelease() {
  while (digitalRead(PIN_BTN_PWR) == LOW || digitalRead(PIN_BTN_BOOT) == LOW) delay(10);
  delay(30);
}

static int move(int &cursor, Key k, int n) {
  const int step = k == Key::Down ? 1 : k == Key::Up ? -1 : 0;
  cursor = (cursor + n + step) % n;
  return step;
}

// Use the normal menu controls without extending the confirmation window.
// Return the final selection in prompt so the next partial update starts
// from the image the user actually saw.
bool waitEndConfirmation(View &prompt) {
  const uint32_t now = rtcNow();
  if (!now || now >= prompt.cur->e) return false;
  const uint32_t limit = min<uint32_t>(END_CONFIRM_S, prompt.cur->e - now) * 1000u;
  const uint32_t start = millis();
  for (;;) {
    const uint32_t elapsed = millis() - start;
    if (elapsed >= limit) return false;
    const Key k = waitKey(limit - elapsed);
    if (k == Key::None || k == Key::Back || millis() - start >= limit) return false;
    if (k == Key::Select) return prompt.endChoice == 0;
    const View before = prompt;
    move(prompt.endChoice, k, 2);
    renderSwap(before, false, prompt, false);
  }
}

static void setRow(Row &r, const char *text, const char *value = "", int8_t check = -1) {
  strlcpy(r.text, text, sizeof r.text);
  strlcpy(r.value, value, sizeof r.value);
  utf8Trim(r.text);
  utf8Trim(r.value);
  r.check = check;
}

// ---------------------------------------------------------------- meetings
// Checked = this meeting switches the badge to "In a meeting".
// Recurring meetings share one choice for the whole series.
static bool meetingsMenu() {
  static Row rows[MAX_EVENTS + 1];
  const uint32_t now = rtcNow();
  int idx[MAX_EVENTS], n = 0;
  for (int i = 0; i < st.n; i++)
    if (!now || st.ev[i].e > now) idx[n++] = i;

  int cursor = 0;
  for (;;) {
    for (int j = 0; j < n; j++) {
      const Event &e = st.ev[idx[j]];
      char t[8], text[96];
      fmtTime(e.s, t, sizeof t);
      snprintf(text, sizeof text, "%s %s %s", weekday(e.s), t, eventTitle(e));
      setRow(rows[j], text, "", eventAlerts(e) ? 1 : 0);
    }
    setRow(rows[n], tr(S_BACK));
    drawList(tr(S_MEETINGS), rows, n + 1, cursor, false);

    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == n)) return false;
    if (k == Key::Select) {
      const Event &e = st.ev[idx[cursor]];
      setChoice(e.k, !eventAlerts(e));
      dirty = true;
    }
    move(cursor, k, n + 1);
  }
}

// ---------------------------------------------------------------- settings
// One settings group: draws the rows, toggles on Select. Returns true on timeout.
static bool settingsGroup(Str title, int (*fill)(Row *), bool (*act)(int)) {
  static Row rows[MAX_REMINDERS + 4];  // count, reminder times, chime, countdown and back
  int cursor = 0;
  for (;;) {
    const int n = fill(rows);
    setRow(rows[n], tr(S_BACK));
    drawList(tr(title), rows, n + 1, cursor, false);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == n)) return false;
    if (k == Key::Select) {
      dirty = true;
      if (act(cursor)) return true;
    }
    move(cursor, k, n + 1);
  }
}

static void syncValue(char *b, size_t n) {
  if (cfg.syncMin == 0) snprintf(b, n, "%s", tr(S_MANUAL));
  else snprintf(b, n, tr(S_MINUTES), cfg.syncMin);
}

// When the calendar syncs by itself. Manual = only with BOOT or Menu > Sync now.
static bool syncSettings() {
  return settingsGroup(S_GROUP_SYNC, [](Row *rows) {
    char b[24];
    syncValue(b, sizeof b);
    setRow(rows[0], tr(S_SYNC_EVERY), b);
    snprintf(b, sizeof b, "%d:00", cfg.workStart);
    setRow(rows[1], tr(S_WORK_STARTS), b);
    snprintf(b, sizeof b, "%d:00", cfg.workEnd);
    setRow(rows[2], tr(S_WORK_ENDS), b);
    setRow(rows[3], tr(S_WEEKENDS), tr(cfg.weekends ? S_SYNC : S_OFF));
    return 4;
  }, [](int c) {
    switch (c) {
      case 0: cfg.syncMin = cfg.syncMin == 15 ? 30 : cfg.syncMin == 30 ? 60 : cfg.syncMin == 60 ? 0 : 15; break;
      case 1: cfg.workStart = cfg.workStart >= 11 ? 6 : cfg.workStart + 1; break;
      case 2: cfg.workEnd = cfg.workEnd >= 22 ? 16 : cfg.workEnd + 1; break;
      case 3: cfg.weekends = !cfg.weekends; break;
    }
    return false;
  });
}

// Which meetings switch the badge to "In a meeting" (unless chosen in Menu > Meetings).
static bool meetingSettings() {
  return settingsGroup(S_GROUP_WHICH, [](Row *rows) {
    setRow(rows[0], tr(S_NEW_MEETINGS), tr(cfg.alertNew ? S_ALERT : S_IGNORE));
    setRow(rows[1], tr(S_ONLY_ME), tr(cfg.alertSolo ? S_ALERT : S_IGNORE));
    setRow(rows[2], tr(S_SHOWN_FREE), tr(cfg.alertFree ? S_ALERT : S_IGNORE));
    setRow(rows[3], tr(S_RESET_CHOICES));
    return 4;
  }, [](int c) {
    switch (c) {
      case 0: cfg.alertNew = !cfg.alertNew; break;
      case 1: cfg.alertSolo = !cfg.alertSolo; break;
      case 2: cfg.alertFree = !cfg.alertFree; break;
      case 3: {
        clearChoices();
        const char *l[] = {tr(S_CLEARED_1), tr(S_CLEARED_2), tr(S_CLEARED_3)};
        drawLines(tr(S_GROUP_WHICH), l, 3, false);
        return waitKey() == Key::None;
      }
    }
    return false;
  });
}

// Pick the step with PWR. Repeated BOOT presses adjust the time in the title.
static bool editReminder(int slot) {
  static Row rows[5];
  constexpr int steps[] = {1, -1, 5, -5};
  for (int i = 0; i < 4; i++) {
    char label[24];
    label[0] = steps[i] > 0 ? '+' : '-';
    snprintf(label + 1, sizeof label - 1, tr(S_MINUTES), abs(steps[i]));
    setRow(rows[i], label);
  }
  setRow(rows[4], tr(S_BACK));
  int cursor = 0;
  for (;;) {
    char title[32];
    snprintf(title, sizeof title, tr(S_MIN_BEFORE), cfg.reminders.minutes[slot]);
    drawList(title, rows, 5, cursor, false);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == 4)) return false;
    if (k == Key::Select) cfg.reminders.adjust(slot, steps[cursor]);
    move(cursor, k, 5);
  }
}

static bool reminderSettings() {
  return settingsGroup(S_REMINDERS, [](Row *rows) {
    char label[32], value[24];
    snprintf(value, sizeof value, "%d", cfg.reminders.count);
    setRow(rows[0], tr(S_REMINDER_COUNT), value);
    if (!cfg.reminders.count) return 1;
    for (int i = 0; i < cfg.reminders.count; i++) {
      snprintf(label, sizeof label, tr(S_REMINDER_N), i + 1);
      snprintf(value, sizeof value, tr(S_MINUTES), cfg.reminders.minutes[i]);
      setRow(rows[i + 1], label, value);
    }
    setRow(rows[cfg.reminders.count + 1], tr(S_CHIME), tr(cfg.reminders.sound ? S_ON : S_OFF));
    setRow(rows[cfg.reminders.count + 2], tr(S_COUNTDOWN), tr(cfg.countdown ? S_ON : S_OFF));
    return cfg.reminders.count + 3;
  }, [](int c) {
    if (c == 0) cfg.reminders.count = (cfg.reminders.count + 1) % (MAX_REMINDERS + 1);
    else if (c <= cfg.reminders.count) return editReminder(c - 1);
    else if (c == cfg.reminders.count + 1) cfg.reminders.sound = !cfg.reminders.sound;
    else cfg.countdown = !cfg.countdown;
    return false;
  });
}

static const char *toneName(Ringtone tone, bool enabled) {
  return tr(enabled ? (Str)(S_TONE_DROPS + (int)tone) : S_SILENT);
}

// Scrolling is silent. Select checks the new tone and plays it once, even
// when it was already selected. Silent shares the existing on/off switches.
static bool pickTone(Chime kind) {
  constexpr int silent = (int)Ringtone::Count, back = silent + 1;
  static Row rows[back + 1];
  const bool reminder = kind == Chime::Reminder;
  Ringtone &tone = reminder ? cfg.reminderTone : cfg.meetingTone;
  bool &enabled = reminder ? cfg.reminders.sound : cfg.chime;
  int cursor = enabled ? (int)tone : silent;
  bool preview = false;
  for (;;) {
    for (int i = 0; i < silent; i++) {
      const auto option = (Ringtone)i;
      const unsigned tenths = (chimeDurationMs(kind, option) + 50) / 100;
      char duration[16];
      const char decimal = cfg.lang == LANG_EN || cfg.lang == LANG_ZH ? '.' : ',';
      snprintf(duration, sizeof duration, "%u%c%u s", tenths / 10, decimal, tenths % 10);
      setRow(rows[i], toneName(option, true), duration, enabled && tone == option);
    }
    setRow(rows[silent], tr(S_SILENT), "", !enabled);
    setRow(rows[back], tr(S_BACK));
    drawList(tr(reminder ? S_REMINDERS : S_MEETING_START), rows, back + 1, cursor, false);
    if (preview) {
      playChime(kind);
      preview = false;
    }
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == back)) return false;
    if (k == Key::Select) {
      enabled = cursor != silent;
      if (enabled) tone = (Ringtone)cursor;
      preview = enabled;
      dirty = true;
    }
    move(cursor, k, back + 1);
  }
}

static bool toneSettings() {
  return settingsGroup(S_TONES, [](Row *rows) {
    setRow(rows[0], tr(S_REMINDERS), toneName(cfg.reminderTone, cfg.reminders.sound));
    setRow(rows[1], tr(S_MEETING_START), toneName(cfg.meetingTone, cfg.chime));
    return 2;
  }, [](int c) { return pickTone(c == 0 ? Chime::Reminder : Chime::Meeting); });
}

static bool screenSettings() {
  static_assert(S_MOTION_DROP3D - S_MOTION_INK + 1 == (int)MenuEffect::Count);
  static_assert(S_POWER_ICON - S_POWER_BOTH + 1 == (int)BatteryDisplay::Count);
  return settingsGroup(S_GROUP_SCREEN, [](Row *rows) {
    setRow(rows[0], tr(S_SHOW_TITLES), tr(cfg.showTitles ? S_ON : S_OFF));
    setRow(rows[1], tr(S_START_CHIME), tr(cfg.chime ? S_ON : S_OFF));
    setRow(rows[2], tr(S_TEST_CHIME));
    setRow(rows[3], tr(S_LANGUAGE), langName(cfg.lang));
    setRow(rows[4], tr(S_THEME), tr((Str)(S_THEME_CLASSIC + cfg.theme)));
    setRow(rows[5], tr(S_MENU_EFFECT), tr((Str)(S_MOTION_INK + (int)cfg.menuEffect)));
    setRow(rows[6], tr(S_BATTERY), tr((Str)(S_POWER_BOTH + (int)cfg.batteryDisplay)));
    return 7;
  }, [](int c) {
    switch (c) {
      case 0: cfg.showTitles = !cfg.showTitles; break;
      case 1: cfg.chime = !cfg.chime; break;
      case 2: playChime(); break;
      case 3: cfg.lang = (cfg.lang + 1) % LANG_COUNT; break;
      case 4: cfg.theme = (cfg.theme + 1) % THEME_COUNT; break;
      case 5: cfg.menuEffect = (MenuEffect)(((int)cfg.menuEffect + 1) % (int)MenuEffect::Count); break;
      case 6: cfg.batteryDisplay = (BatteryDisplay)(((int)cfg.batteryDisplay + 1) % (int)BatteryDisplay::Count); break;
    }
    return false;
  });
}

// Check GitHub for a newer firmware and offer to install it.
static bool checkUpdateNow() {
  const char *wait[] = {tr(S_CHECKING)};
  drawLines(tr(S_UPDATES), wait, 1, false);
  char latest[16] = "", line[48];
  const bool ok = connectWifi() && otaLatest(latest, sizeof latest);
  if (!ok || !otaIsNewer(latest)) {
    wifiOff();
    snprintf(line, sizeof line, "%s", tr(ok ? S_UP_TO_DATE : S_CHECK_FAILED));
    char cur[32];
    snprintf(cur, sizeof cur, "%s: %s", tr(S_VERSION), fwVersion());
    const char *res[] = {line, cur, "", tr(S_PRESS_ANY)};
    drawLines(tr(S_UPDATES), res, 4, false);
    return waitKey() == Key::None;
  }
  snprintf(line, sizeof line, tr(S_NEW_VERSION), latest);
  static Row rows[2];
  int cursor = 0;
  for (;;) {
    setRow(rows[0], tr(S_INSTALL));
    setRow(rows[1], tr(S_BACK));
    drawList(line, rows, 2, cursor, false);
    const Key k = waitKey();
    if (k == Key::None || k == Key::Back || (k == Key::Select && cursor == 1)) {
      wifiOff();
      return k == Key::None;
    }
    if (k == Key::Select) {
      static char ver[16];
      strlcpy(ver, latest, sizeof ver);
      drawUpdating(ver, 0);
      otaInstall(ver, [](int pct) { drawUpdating(ver, pct); });  // restarts on success
      wifiOff();
      const char *res[] = {tr(S_UPDATE_FAILED), "", "", tr(S_PRESS_ANY)};
      drawLines(tr(S_UPDATES), res, 4, true);
      return waitKey() == Key::None;
    }
    move(cursor, k, 2);
  }
}

static bool updateSettings() {
  return settingsGroup(S_UPDATES, [](Row *rows) {
    setRow(rows[0], tr(S_AUTOMATIC), tr(cfg.autoUpdate ? S_ON : S_OFF));
    setRow(rows[1], tr(S_CHECK_NOW));
    setRow(rows[2], tr(S_VERSION), fwVersion());
    return 3;
  }, [](int c) {
    if (c == 0) cfg.autoUpdate = !cfg.autoUpdate;
    if (c == 1) return checkUpdateNow();
    return false;
  });
}

// A weather-only request must not overwrite the calendar's last error.
static bool withWeatherWifi(const std::function<bool()> &request) {
  const char *wait[] = {tr(S_WEATHER_WAIT)};
  drawLines(tr(S_WEATHER), wait, 1, false);
  char previous[sizeof st.lastErr];
  memcpy(previous, st.lastErr, sizeof previous);
  const bool ok = connectWifi() && request();
  wifiOff();
  memcpy(st.lastErr, previous, sizeof previous);
  return ok;
}

static bool weatherMessage(Str message) {
  const char *lines[] = {tr(message), "", tr(S_PRESS_ANY)};
  drawLines(tr(S_WEATHER), lines, 3, false);
  return waitKey() == Key::None;
}

static bool refreshWeather(weather::Request request, const weather::City *choice = nullptr, int network = -1) {
  const bool ok = withWeatherWifi([&] {
    return (network < 0 || st.netIdx == network) && weather::refresh(rtcNow(), request, choice);
  });
  return !ok && weatherMessage(S_NO_WEATHER);
}

static bool pickCity() {
  String query;
  const auto result = runCitySetup(query);
  if (result != SetupResult::Saved) return result == SetupResult::TimedOut;
  static weather::City cities[weather::MAX_CITIES];
  int n = 0;
  if (!withWeatherWifi([&] {
        n = weather::search(query.c_str(), cities);
        return n >= 0;
      })) return weatherMessage(S_NO_WEATHER);
  if (!n) return weatherMessage(S_NO_CITY);
  const int network = st.netIdx;
  static Row rows[weather::MAX_CITIES + 1];
  for (int i = 0; i < n; ++i) {
    const auto &c = cities[i];
    char name[96];
    snprintf(name, sizeof name, "%.47s%s%.31s", c.name, c.region[0] ? ", " : "", c.region);
    setRow(rows[i], name, c.country);
  }
  setRow(rows[n], tr(S_BACK));
  int cursor = 0;
  for (;;) {
    drawList(tr(S_PICK_CITY), rows, n + 1, cursor, false);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == n)) return false;
    if (k == Key::Select) return refreshWeather(weather::Request::Refresh, &cities[cursor], network);
    move(cursor, k, n + 1);
  }
}

static bool weatherSettings() {
  return settingsGroup(S_WEATHER, [](Row *rows) {
    setRow(rows[0], tr(S_WEATHER), tr(cfg.weatherEnabled ? S_ON : S_OFF));
    int n = 1;
    if (cfg.weatherEnabled) {
      const auto &city = weather::city();
      const auto now = weather::at(rtcNow());
      char temp[12] = "--";
      if (now.known()) snprintf(temp, sizeof temp, "%d°C", (int)now.celsius);
      setRow(rows[n++], tr(S_CITY), city.name[0] ? city.name : "--");
      setRow(rows[n++], tr(S_CORRECT_CITY), "QR");
      setRow(rows[n++], tr(S_DETECT_CITY));
      setRow(rows[n++], tr(S_REFRESH_WX), temp);
    } else {
      setRow(rows[n++], tr(S_WX_SOURCE), "ipwho.is");
    }
    setRow(rows[n++], tr(S_SOURCES), "Open-Meteo");
    return n;
  }, [](int c) {
    if (c == 0) {
      cfg.weatherEnabled = !cfg.weatherEnabled;
      weather::load();
      return cfg.weatherEnabled && refreshWeather(weather::Request::Refresh);
    }
    if (cfg.weatherEnabled) {
      if (c == 1) {
        const auto &city = weather::city();
        const auto now = weather::at(rtcNow());
        const char *lines[] = {city.name, city.region, city.country, "",
                               tr(now.known() ? (Str)(S_WX_CLEAR + (int)now.sky - 1) : S_NO_WEATHER),
                               "Open-Meteo", "", tr(S_PRESS_ANY)};
        drawLines(tr(S_CITY), lines, 8, false);
        return waitKey() == Key::None;
      }
      if (c == 2) return pickCity();
      if (c == 3) return refreshWeather(weather::Request::Locate);
      if (c == 4) return refreshWeather(weather::Request::Refresh);
    }
    const char *lines[] = {tr(S_WEATHER), "Open-Meteo · CC BY 4.0", "open-meteo.com",
                           tr(S_WX_SOURCE), "ipwho.is", tr(S_CITY), "GeoNames · CC BY", tr(S_PRESS_ANY)};
    drawLines(tr(S_SOURCES), lines, 8, false);
    return waitKey() == Key::None;
  });
}

static bool settingsMenu() {
  int cursor = 0, step = 0;
  for (;;) {
    char sync[24], count[8];
    syncValue(sync, sizeof sync);
    snprintf(count, sizeof count, "%d", cfg.reminders.count);
    const MenuItem items[] = {
      {S_GROUP_SYNC, sync}, {S_GROUP_WHICH}, {S_REMINDERS, cfg.reminders.count ? count : tr(S_OFF)},
      {S_TONES}, {S_GROUP_SCREEN, tr((Str)(S_THEME_CLASSIC + cfg.theme))},
      {S_UPDATES, tr(cfg.autoUpdate ? S_AUTOMATIC : S_OFF)},
      {S_WEATHER, cfg.weatherEnabled && weather::city().name[0] ? weather::city().name :
                  tr(cfg.weatherEnabled ? S_ON : S_OFF)}, {S_W_BACK}
    };
    constexpr int n = sizeof items / sizeof items[0];
    drawCarousel(S_SETTINGS, items, n, cursor, false, step);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back) return false;
    if (k == Key::Select) {
      bool timedOut = false;
      switch (items[cursor].label) {
        case S_GROUP_SYNC: timedOut = syncSettings(); break;
        case S_GROUP_WHICH: timedOut = meetingSettings(); break;
        case S_REMINDERS: timedOut = reminderSettings(); break;
        case S_TONES: timedOut = toneSettings(); break;
        case S_GROUP_SCREEN: timedOut = screenSettings(); break;
        case S_UPDATES: timedOut = updateSettings(); break;
        case S_WEATHER: timedOut = weatherSettings(); break;
        default: return false;
      }
      if (timedOut) return true;
    }
    step = move(cursor, k, n);
  }
}

// ---------------------------------------------------------------- Wi-Fi
// Returns true if the menu timed out.
static bool forgetMenu(int net) {
  static Row rows[2];
  char text[64];
  snprintf(text, sizeof text, tr(S_FORGET), netAt(net).ssid);
  setRow(rows[0], text);
  setRow(rows[1], tr(S_BACK));
  int cursor = 1;  // start on Back so a double press can't delete
  for (;;) {
    drawList(tr(S_WIFI), rows, 2, cursor, false);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == 1)) return false;
    if (k == Key::Select) {
      forgetNet(net);
      return false;
    }
    move(cursor, k, 2);
  }
}

static bool wifiMenu() {
  static Row rows[MAX_NETS + 2];
  int cursor = 0;
  for (;;) {
    const int n = netCount();
    for (int i = 0; i < n; i++)
      setRow(rows[i], netAt(i).ssid, st.wifiCached && st.netIdx == i ? tr(S_IN_USE) : "");
    setRow(rows[n], tr(n < MAX_NETS ? S_ADD_NET : S_ADD_NET_FULL));
    setRow(rows[n + 1], tr(S_BACK));
    cursor = min(cursor, n + 1);
    drawList(tr(S_WIFI), rows, n + 2, cursor, false);

    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == n + 1)) return false;
    if (k == Key::Select && cursor == n) {
      const SetupResult r = runWifiSetup();
      if (r == SetupResult::TimedOut) return true;
      if (r == SetupResult::Saved) dirty = true;
      continue;
    }
    if (k == Key::Select) {
      if (forgetMenu(cursor)) return true;
      continue;
    }
    move(cursor, k, n + 2);
  }
}

// ---------------------------------------------------------------- info + sync
// Measured drain since the cable came off; needs a few % of drop to say anything.
void batteryLife(char *out, size_t n, int pct) {
  const uint32_t now = rtcNow();
  if (pct < 0) { snprintf(out, n, "%s", tr(S_LASTS_NOBATT)); return; }
  if (Serial.isPlugged()) { snprintf(out, n, "%s", tr(S_LASTS_CABLE)); return; }
  if (!st.battRefT || !now || now <= st.battRefT) { snprintf(out, n, "%s", tr(S_LASTS_MEAS)); return; }
  const float hours = (now - st.battRefT) / 3600.0f;
  const int drop = st.battRefPct - pct;
  if (drop < 3 || hours < 6) {
    snprintf(out, n, tr(S_LASTS_MEAS_H), hours);
    return;
  }
  const float days = pct / (drop / hours) / 24.0f;
  if (days >= 2) snprintf(out, n, tr(S_LASTS_DAYS), days);
  else snprintf(out, n, tr(S_LASTS_HOURS), days * 24);
}

static bool infoScreen() {
  char l[8][64];
  const float v = batteryVolts();
  const int p = batteryPercent(v);
  if (p < 0) snprintf(l[0], sizeof l[0], "%s", tr(S_BATT_NONE));
  else snprintf(l[0], sizeof l[0], tr(S_BATT_FMT), v, p);
  batteryLife(l[7], sizeof l[7], p);
  char t[8];
  if (st.lastSyncOk) {
    fmtTime(st.lastSyncOk, t, sizeof t);
    snprintf(l[1], sizeof l[1], tr(S_LAST_SYNC), weekday(st.lastSyncOk), t);
  } else {
    snprintf(l[1], sizeof l[1], "%s", tr(S_LAST_SYNC_NO));
  }
  fmtTime(st.nextSyncAt, t, sizeof t);
  if (cfg.syncMin == 0) snprintf(l[2], sizeof l[2], tr(S_NEXT_SYNC), tr(S_MANUAL), "");
  else snprintf(l[2], sizeof l[2], tr(S_NEXT_SYNC), weekday(st.nextSyncAt), t);
  int alerting = 0;
  for (int i = 0; i < st.n; i++) alerting += eventAlerts(st.ev[i]);
  snprintf(l[3], sizeof l[3], tr(S_MEETINGS_FMT), st.n, alerting);
  snprintf(l[4], sizeof l[4], "%s", st.lastErr[0] ? st.lastErr : tr(S_NO_ERRORS));
  float full, empty;
  batteryCalInfo(full, empty);
  snprintf(l[5], sizeof l[5], tr(S_SCALE_FMT), empty, full, st.boots);
  snprintf(l[6], sizeof l[6], tr(S_WIFI_FMT), netCount(), st.wifiCached ? netAt(st.netIdx).ssid : tr(S_NONE_IN_USE));
  const char *lines[] = {l[0], l[7], l[1], l[2], l[3], l[4], l[5], l[6]};
  drawLines(tr(S_INFO), lines, 8, false);
  return waitKey() == Key::None;
}

static bool syncNow() {
  const char *wait[] = {tr(S_CONNECTING_1), tr(S_CONNECTING_2)};
  drawLines(tr(S_SYNC_NOW), wait, 2, false);
  uint32_t now = rtcNow();
  const bool ok = syncCalendar(now);
  char r[64];
  if (ok) snprintf(r, sizeof r, tr(S_DONE_FMT), st.n);
  else snprintf(r, sizeof r, "%s", tr(S_FAILED));
  const char *res[] = {r, ok ? "" : st.lastErr, "", tr(S_PRESS_ANY)};
  drawLines(tr(S_SYNC_NOW), res, 4, false);
  return waitKey() == Key::None;
}

static bool batteryScreen() {
  drawBatteryChart();
  return waitKey() == Key::None;
}

// ---------------------------------------------------------------- main menu
void runMenu() {
  waitRelease();  // ignore the press that woke us
  epdOn();
  const Settings before = cfg;
  dirty = false;
  int cursor = 0, step = 0;
  bool full = true;
  for (;;) {
    int alerting = 0;
    for (int i = 0; i < st.n; i++) alerting += eventAlerts(st.ev[i]);
    char count[12];
    snprintf(count, sizeof count, "%d/%d", alerting, st.n);
    char pct[12] = "";
    if (uiBattPct >= 0) snprintf(pct, sizeof pct, "%d%%", uiBattPct);
    const MenuItem items[] = {
      {S_MEETINGS, count}, {S_SYNC_NOW}, {S_WIFI, st.wifiCached ? netAt(st.netIdx).ssid : nullptr},
      {S_SETTINGS}, {S_INFO}, {S_BATTERY, pct}, {S_EXIT}
    };
    constexpr int n = sizeof items / sizeof items[0];
    drawCarousel(S_MENU, items, n, cursor, full, step);
    full = false;

    const Key k = waitKey();
    if (k == Key::None || k == Key::Back) break;
    if (k == Key::Select) {
      bool timedOut = false;
      switch (items[cursor].label) {
        case S_MEETINGS: timedOut = meetingsMenu(); break;
        case S_SYNC_NOW: timedOut = syncNow(); break;
        case S_WIFI: timedOut = wifiMenu(); break;
        case S_SETTINGS: timedOut = settingsMenu(); break;
        case S_INFO: timedOut = infoScreen(); break;
        case S_BATTERY: timedOut = batteryScreen(); break;
        default: timedOut = true; break;
      }
      if (timedOut) break;
    }
    step = move(cursor, k, n);
  }
  if (dirty) {
    saveSettings();
    LOG("settings saved\n");
  }
  // Schedule or work-hour changes: re-plan from a fresh sync right away.
  if (before.syncMin != cfg.syncMin || before.workStart != cfg.workStart ||
      before.workEnd != cfg.workEnd || before.weekends != cfg.weekends) st.nextSyncAt = 0;
  closeMenuDisplay();
}
