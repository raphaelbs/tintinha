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

static Key waitKey(uint32_t limit = MENU_TIMEOUT_S * 1000u) {
  const uint32_t t0 = millis();
  uint32_t checkAt = min(limit, menuReminderDelayMs());
  while (millis() - t0 < limit) {
    for (int pin : {PIN_BTN_BOOT, PIN_BTN_PWR}) {
      if (digitalRead(pin) != LOW) continue;
      delay(20);  // debounce
      if (digitalRead(pin) != LOW) continue;
      const uint32_t p = millis();
      while (digitalRead(pin) == LOW && millis() - p < LONG_PRESS_MS) delay(5);
      const bool longPress = digitalRead(pin) == LOW;
      while (digitalRead(pin) == LOW) delay(5);
      delay(30);
      if (pin == PIN_BTN_PWR) return longPress ? Key::Up : Key::Down;
      return longPress ? Key::Back : Key::Select;
    }
    const uint32_t spent = millis() - t0;
    if (spent < checkAt) idleUntilKey(checkAt - spent);
    else if (spent < limit) checkAt = spent + min(limit - spent, menuReminderDelayMs());
  }
  return Key::None;
}

bool waitEndConfirmation(uint32_t scheduledEnd) {
  const uint32_t now = rtcNow();
  if (!now || now >= scheduledEnd) return false;
  const uint32_t seconds = min<uint32_t>(END_CONFIRM_S, scheduledEnd - now);
  return waitKey(seconds * 1000u) == Key::Select;
}

static void waitRelease() {
  while (digitalRead(PIN_BTN_PWR) == LOW || digitalRead(PIN_BTN_BOOT) == LOW) delay(10);
  delay(30);
}

static void move(int &cursor, Key k, int n) {
  if (k == Key::Down) cursor = (cursor + 1) % n;
  if (k == Key::Up) cursor = (cursor + n - 1) % n;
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
  static Row rows[8];
  static_assert(MAX_REMINDERS + 3 <= 8, "Need room for count, reminders, chime and back");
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
    return cfg.reminders.count + 2;
  }, [](int c) {
    if (c == 0) cfg.reminders.count = (cfg.reminders.count + 1) % (MAX_REMINDERS + 1);
    else if (c <= cfg.reminders.count) return editReminder(c - 1);
    else cfg.reminders.sound = !cfg.reminders.sound;
    return false;
  });
}

static bool screenSettings() {
  return settingsGroup(S_GROUP_SCREEN, [](Row *rows) {
    setRow(rows[4], tr(S_THEME), tr((Str)(S_THEME_CLASSIC + cfg.theme)));
    setRow(rows[0], tr(S_SHOW_TITLES), tr(cfg.showTitles ? S_ON : S_OFF));
    setRow(rows[1], tr(S_START_CHIME), tr(cfg.chime ? S_ON : S_OFF));
    setRow(rows[2], tr(S_TEST_CHIME));
    setRow(rows[3], tr(S_LANGUAGE), langName(cfg.lang));
    return 5;
  }, [](int c) {
    switch (c) {
      case 0: cfg.showTitles = !cfg.showTitles; break;
      case 1: cfg.chime = !cfg.chime; break;
      case 2: playChime(); break;
      case 3: cfg.lang = (cfg.lang + 1) % LANG_COUNT; break;
      case 4: cfg.theme = (cfg.theme + 1) % THEME_COUNT; break;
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

static bool settingsMenu() {
  static Row rows[6];
  int cursor = 0;
  for (;;) {
    char b[24];
    syncValue(b, sizeof b);
    setRow(rows[0], tr(S_GROUP_SYNC), b);
    setRow(rows[1], tr(S_GROUP_WHICH), ">");
    snprintf(b, sizeof b, "%d", cfg.reminders.count);
    setRow(rows[2], tr(S_REMINDERS), cfg.reminders.count ? b : tr(S_OFF));
    setRow(rows[3], tr(S_GROUP_SCREEN), ">");
    setRow(rows[4], tr(S_UPDATES), tr(cfg.autoUpdate ? S_AUTOMATIC : S_OFF));
    setRow(rows[5], tr(S_BACK));
    drawList(tr(S_SETTINGS), rows, 6, cursor, false, fwVersion());
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == 5)) return false;
    if (k == Key::Select) {
      const bool timedOut = cursor == 0   ? syncSettings()
                            : cursor == 1 ? meetingSettings()
                            : cursor == 2 ? reminderSettings()
                            : cursor == 3 ? screenSettings()
                                          : updateSettings();
      if (timedOut) return true;
    }
    move(cursor, k, 6);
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
  static Row rows[7];
  int cursor = 0;
  bool full = true;
  for (;;) {
    int alerting = 0;
    for (int i = 0; i < st.n; i++) alerting += eventAlerts(st.ev[i]);
    char count[12];
    snprintf(count, sizeof count, "%d/%d", alerting, st.n);
    setRow(rows[0], tr(S_MEETINGS), count);
    setRow(rows[1], tr(S_SYNC_NOW));
    setRow(rows[2], tr(S_WIFI), st.wifiCached ? netAt(st.netIdx).ssid : "");
    setRow(rows[3], tr(S_SETTINGS));
    setRow(rows[4], tr(S_INFO));
    char pct[12] = "";
    if (uiBattPct >= 0) snprintf(pct, sizeof pct, "%d%%", uiBattPct);
    setRow(rows[5], tr(S_BATTERY), pct);
    setRow(rows[6], tr(S_EXIT));
    drawList(tr(S_MENU), rows, 7, cursor, full, fwVersion());
    full = false;

    const Key k = waitKey();
    if (k == Key::None || k == Key::Back) break;
    if (k == Key::Select) {
      bool timedOut = false;
      switch (cursor) {
        case 0: timedOut = meetingsMenu(); break;
        case 1: timedOut = syncNow(); break;
        case 2: timedOut = wifiMenu(); break;
        case 3: timedOut = settingsMenu(); break;
        case 4: timedOut = infoScreen(); break;
        case 5: timedOut = batteryScreen(); break;
        case 6: timedOut = true; break;
      }
      if (timedOut) break;
    }
    move(cursor, k, 7);
  }
  if (dirty) {
    saveSettings();
    LOG("settings saved\n");
  }
  // Schedule or work-hour changes: re-plan from a fresh sync right away.
  if (before.syncMin != cfg.syncMin || before.workStart != cfg.workStart ||
      before.workEnd != cfg.workEnd || before.weekends != cfg.weekends) st.nextSyncAt = 0;
  epdOff();
}
