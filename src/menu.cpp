// On-device menu, opened by waking the badge with Plic, the upper button.
//
//   Plic (top)    short = next      long = previous
//   Ploc (bottom) short = select    long = back
//
// Closes by itself after MENU_TIMEOUT_S without a key.
#include <driver/gpio.h>
#include <esp_sleep.h>
#include "app.h"

enum class Key : uint8_t { None, Down, Up, Select, Back };

static bool dirty = false;  // settings or meeting choices changed
static bool rejoined = false;  // the badge was offline and Wi-Fi works again

// Waiting for a key: light sleep, woken by a button (GPIO wake-up) or the timeout,
// instead of polling. Same idea as InkBoy's menu_idle.c. Not while a computer is
// connected: light sleep drops the USB serial link.
static void idleUntilKey(uint32_t ms) {
  if (ms == 0) return;
  if (Serial.isPlugged()) {
    delay(min<uint32_t>(ms, 10));
    return;
  }
  for (int pin : {PIN_PLIC, PIN_PLOC}) gpio_wakeup_enable((gpio_num_t)pin, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_light_sleep_start();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  for (int pin : {PIN_PLIC, PIN_PLOC}) gpio_wakeup_disable((gpio_num_t)pin);
}

// Both the display's BUSY callback and waitKey run on the menu thread.
// Keep sampling even with actions pending. Classify a hold from the sampled
// edges, never from how long the action waited for the display.
struct Button {
  bool raw = false, down = false;
  uint32_t changedAt = 0, pressedAt = 0;

  Key sample(int pin, uint32_t now, Key tap, Key hold) {
    Key result = Key::None;
    if (raw != down && now - changedAt >= 20) {
      down = raw;
      if (down) pressedAt = changedAt;
      else result = changedAt - pressedAt >= LONG_PRESS_MS + 20 ? hold : tap;
    }
    const bool low = digitalRead(pin) == LOW;
    if (low != raw) {
      raw = low;
      changedAt = now;
    }
    return result;
  }
};

static struct MenuInput {
  Button plic, ploc;
  static constexpr int capacity = 16;
  Key pending[capacity];
  uint8_t head = 0, size = 0;

  void push(Key key) {
    if (key == Key::None || size == capacity) return;
    pending[(head + size) % capacity] = key;
    ++size;
  }
  Key pop() {
    const Key key = pending[head];
    head = (head + 1) % capacity;
    --size;
    return key;
  }
} input;

bool pollMenuPress() {
  const uint32_t now = millis();
  input.push(input.plic.sample(PIN_PLIC, now, Key::Down, Key::Up));
  input.push(input.ploc.sample(PIN_PLOC, now, Key::Select, Key::Back));
  return input.size || input.plic.down || input.ploc.down;
}

static Key waitKey(uint32_t limit = MENU_TIMEOUT_S * 1000u, bool keepWifi = false) {
  const uint32_t t0 = millis();
  uint32_t checkAt = 0, hideAt = KEYS_MS;
  while (millis() - t0 < limit) {
    const bool active = pollMenuPress();
    if (input.size) return input.pop();
    if (active || input.plic.raw || input.ploc.raw) { delay(5); continue; }
    const uint32_t spent = millis() - t0;
    if (spent >= limit) break;
    if (spent >= hideAt) {
      hideAt = UINT32_MAX;
      hideMenuKeys();
    } else if (spent >= checkAt) checkAt = spent + min(limit - spent, menuAlertDelayMs());
    else if (keepWifi) delay(min<uint32_t>(10, checkAt - spent));  // light sleep loses Wi-Fi
    else idleUntilKey(min(checkAt, hideAt) - spent);
  }
  input = {};
  return Key::None;
}

void waitRelease() {
  while (digitalRead(PIN_PLIC) == LOW || digitalRead(PIN_PLOC) == LOW) delay(10);
  delay(30);
  input = {};  // the wake or stop-sound press belongs to the previous screen
}

static int move(int &cursor, Key k, int n) {
  const int step = k == Key::Down ? 1 : k == Key::Up ? -1 : 0;
  cursor = (cursor + n + step) % n;
  return step;
}

// Use the normal controls without extending the deadline when Plic moves.
// Keep the final choice in the view for a clean partial redraw on dismissal.
Answer askConfirmation(View &prompt, const View *from, bool syncing, uint32_t until) {
  showPrompt(prompt, from, syncing);
  const uint32_t seconds = prompt.dialog->seconds;
  uint32_t limit = seconds * 1000u;
  if (until) {
    const uint32_t now = rtcNow();
    limit = now && now < until ? min<uint32_t>(seconds, until - now) * 1000u : 0;
  }
  const uint32_t start = millis();
  Answer result = Answer::Timeout;
  for (;;) {
    const uint32_t elapsed = millis() - start;
    if (elapsed >= limit) break;
    const Key k = waitKey(limit - elapsed, prompt.dialog->keepWifi);
    if (k == Key::None || millis() - start >= limit) break;
    if (k == Key::Back || k == Key::Select) {
      result = k == Key::Select && prompt.choice == 0 ? Answer::Confirm : Answer::Cancel;
      break;
    }
    const View before = prompt;
    move(prompt.choice, k, 2);
    showPrompt(prompt, &before, false);
  }
  input = {};
  return result;
}

static void setRow(Row &r, const char *text, const char *value = "", int8_t check = -1) {
  strlcpy(r.text, text, sizeof r.text);
  strlcpy(r.value, value, sizeof r.value);
  utf8Trim(r.text);
  utf8Trim(r.value);
  r.check = check;
}

// ---------------------------------------------------------------- meetings
// The calendar cache also contains recent history for the timeline.
// Only current and future meetings belong in the list and its counts.
static uint8_t meetingCount(uint8_t &alerting) {
  const uint32_t now = rtcNow();
  uint8_t count = 0;
  alerting = 0;
  for (int i = 0; i < st.n; ++i) {
    const Event &e = st.ev[i];
    if (now && e.e <= now) continue;
    ++count;
    alerting += eventAlerts(e);
  }
  return count;
}

// Checked = this meeting switches the badge to "In a meeting".
// Recurring meetings share one choice for the whole series.
static bool meetingsMenu() {
  static Row rows[MAX_EVENTS + 1];
  const uint32_t now = rtcNow();
  int idx[MAX_EVENTS], n = 0;
  for (int i = 0; i < st.n; i++)
    if (!now || st.ev[i].e > now) idx[n++] = i;
  if (!n) {
    const char *lines[] = {tr(S_NO_MEETINGS), "", tr(S_PRESS_ANY)};
    drawLines(tr(S_MEETINGS), lines, 3, false);
    return waitKey() == Key::None;
  }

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

static void clockValue(char *out, size_t n, uint16_t minute) {
  snprintf(out, n, "%02u:%02u", unsigned(minute / 60), unsigned(minute % 60));
}

// Match the reminder editor. A single button can reach any minute of the
// day without cycling through the entire night.
static bool editClock(Str label, uint16_t &minute) {
  constexpr int steps[] = {60, -60, 15, -15, 1, -1};
  constexpr int n = sizeof steps / sizeof steps[0];
  static Row rows[n + 1];
  for (int i = 0; i < n; ++i) {
    char text[24];
    text[0] = steps[i] > 0 ? '+' : '-';
    if (abs(steps[i]) == 60) snprintf(text + 1, sizeof text - 1, "1 %s", tr(S_HOUR_UNIT));
    else snprintf(text + 1, sizeof text - 1, tr(S_MINUTES), abs(steps[i]));
    setRow(rows[i], text);
  }
  setRow(rows[n], tr(S_BACK));
  int cursor = 0;
  for (;;) {
    char title[48], value[8];
    clockValue(value, sizeof value, minute);
    snprintf(title, sizeof title, "%s %s", tr(label), value);
    drawList(title, rows, n + 1, cursor, false);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == n)) return false;
    if (k == Key::Select) minute = (minute + steps[cursor] + 1440) % 1440;
    move(cursor, k, n + 1);
  }
}

static bool inactiveSettings() {
  return settingsGroup(S_INACTIVE, [](Row *rows) {
    char value[8];
    clockValue(value, sizeof value, inactive.from);
    setRow(rows[0], tr(S_BEDTIME), value);
    clockValue(value, sizeof value, inactive.until);
    setRow(rows[1], tr(S_WAKE_TIME), value);
    return 2;
  }, [](int c) {
    return c ? editClock(S_WAKE_TIME, inactive.until) : editClock(S_BEDTIME, inactive.from);
  });
}

// When the calendar syncs by itself. Manual = tap Ploc while free.
static bool syncSettings() {
  return settingsGroup(S_GROUP_SYNC, [](Row *rows) {
    char b[24], from[8], until[8];
    syncValue(b, sizeof b);
    setRow(rows[0], tr(S_SYNC_EVERY), b);
    clockValue(from, sizeof from, inactive.from);
    clockValue(until, sizeof until, inactive.until);
    snprintf(b, sizeof b, "%s-%s", from, until);
    setRow(rows[1], tr(S_INACTIVE), inactive.from == inactive.until ? tr(S_OFF) : b);
    setRow(rows[2], tr(S_WEEKENDS), tr(cfg.weekends ? S_SYNC : S_OFF));
    return 3;
  }, [](int c) {
    switch (c) {
      case 0: cfg.syncMin = cfg.syncMin == 15 ? 30 : cfg.syncMin == 30 ? 60 : cfg.syncMin == 60 ? 0 : 15; break;
      case 1: return inactiveSettings();
      case 2: cfg.weekends = !cfg.weekends; break;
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
        const char *l[] = {tr(S_CLEARED_1), tr(S_CLEARED_2), tr(S_CLEARED_3), "", tr(S_PRESS_ANY)};
        drawLines(tr(S_GROUP_WHICH), l, 5, false);
        return waitKey() == Key::None;
      }
    }
    return false;
  });
}

// Pick the step with Plic. Repeated Ploc presses adjust the time in the title.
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

// The sounds by who makes them.
struct ToneGroup {
  Ringtone tones[4];
  int count;
  int find(Ringtone tone) const {
    for (int i = 0; i < count; i++) if (tones[i] == tone) return i;
    return -1;
  }
};
static constexpr ToneGroup toneGroups[] = {
    {{Ringtone::Drops, Ringtone::Plink, Ringtone::PlicPloc}, 3},
    {{Ringtone::Chirp, Ringtone::Hello, Ringtone::Birdsong, Ringtone::Serenade}, 4},
    {{Ringtone::Call, Ringtone::Pulse}, 2},
};
static const char *toneGroupName(int group) {
  return group == 0 ? "Tintinha" : group == 1 ? "Rabisco" : tr(S_TONES_CLASSIC);
}

// Scrolling is silent. Select checks the new tone and plays it once, even
// when it was already selected.
static bool pickTone(Chime kind, int group) {
  static Row rows[5];
  const ToneGroup &g = toneGroups[group];
  const bool reminder = kind == Chime::Reminder;
  Ringtone &tone = reminder ? cfg.reminderTone : cfg.meetingTone;
  bool &enabled = reminder ? cfg.reminders.sound : cfg.chime;
  int cursor = max(0, g.find(tone));
  bool preview = false;
  for (;;) {
    for (int i = 0; i < g.count; i++) {
      const unsigned tenths = (chimeDurationMs(g.tones[i]) + 50) / 100;
      char duration[16];
      const char decimal = cfg.lang == LANG_EN || cfg.lang == LANG_ZH ? '.' : ',';
      snprintf(duration, sizeof duration, "%u%c%u s", tenths / 10, decimal, tenths % 10);
      setRow(rows[i], toneName(g.tones[i], true), duration, enabled && tone == g.tones[i]);
    }
    setRow(rows[g.count], tr(S_BACK));
    drawList(toneGroupName(group), rows, g.count + 1, cursor, false);
    if (preview) {
      playChime(kind);
      preview = false;
    }
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == g.count)) return false;
    if (k == Key::Select) {
      tone = g.tones[cursor];
      enabled = preview = dirty = true;
    }
    move(cursor, k, g.count + 1);
  }
}

// Opens on the group of the chosen sound, with its name beside it. Silent
// shares the existing on/off switches.
static bool pickToneGroup(Chime kind) {
  constexpr int silent = sizeof toneGroups / sizeof toneGroups[0], back = silent + 1;
  static Row rows[back + 1];
  const bool reminder = kind == Chime::Reminder;
  const Ringtone &tone = reminder ? cfg.reminderTone : cfg.meetingTone;
  bool &enabled = reminder ? cfg.reminders.sound : cfg.chime;
  int cursor = silent;
  if (enabled) for (cursor = 0; toneGroups[cursor].find(tone) < 0;) cursor++;
  for (;;) {
    for (int i = 0; i < silent; i++)
      setRow(rows[i], toneGroupName(i), enabled && toneGroups[i].find(tone) >= 0 ? toneName(tone, true) : "");
    setRow(rows[silent], tr(S_SILENT), "", !enabled);
    setRow(rows[back], tr(S_BACK));
    drawList(tr(reminder ? S_REMINDERS : S_MEETING_START), rows, back + 1, cursor, false);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == back)) return false;
    if (k == Key::Select && cursor == silent) {
      enabled = false;
      dirty = true;
    } else if (k == Key::Select && pickTone(kind, cursor)) return true;
    move(cursor, k, back + 1);
  }
}

static bool toneSettings() {
  return settingsGroup(S_TONES, [](Row *rows) {
    setRow(rows[0], tr(S_REMINDERS), toneName(cfg.reminderTone, cfg.reminders.sound));
    setRow(rows[1], tr(S_MEETING_START), toneName(cfg.meetingTone, cfg.chime));
    return 2;
  }, [](int c) { return pickToneGroup(c == 0 ? Chime::Reminder : Chime::Meeting); });
}

static bool filmTest(bool (*show)(bool (*)())) {
  const char *lines[] = {tr(S_FILM_1), tr(S_FILM_2), tr(S_FILM_3), "", tr(S_FILM_KEYS)};
  drawLines(tr(S_TEST_SCREEN), lines, 5, false);
  const Key k = waitKey();
  if (k != Key::Select) return k == Key::None;
  const bool done = show(pollMenuPress);  // also a tap that ended while the panel was busy
  waitRelease();
  return done && waitKey() == Key::None;
}

static bool screenTest() {
  return settingsGroup(S_TEST_SCREEN, [](Row *rows) {
    setRow(rows[0], tr(S_TEST_TOUR));
    setRow(rows[1], tr(S_TEST_INK));
    return 2;
  }, [](int c) { return filmTest(c ? testPanel : tourPanel); });
}

static bool screenSettings() {
  static_assert(S_POWER_ICON - S_POWER_BOTH + 1 == (int)BatteryDisplay::Count);
  return settingsGroup(S_GROUP_SCREEN, [](Row *rows) {
    setRow(rows[0], tr(S_SHOW_TITLES), tr(cfg.showTitles ? S_ON : S_OFF));
    setRow(rows[1], tr(S_START_CHIME), tr(cfg.chime ? S_ON : S_OFF));
    setRow(rows[2], tr(S_TEST_CHIME));
    setRow(rows[3], tr(S_LANGUAGE), langName(cfg.lang));
    setRow(rows[4], tr(S_ANIMATIONS), tr(cfg.motion == Motion::On ? S_ON : S_OFF));
    setRow(rows[5], tr(S_BATTERY), tr((Str)(S_POWER_BOTH + (int)cfg.batteryDisplay)));
    setRow(rows[6], tr(S_TEST_SCREEN));
    return 7;
  }, [](int c) {
    switch (c) {
      case 0: cfg.showTitles = !cfg.showTitles; break;
      case 1: cfg.chime = !cfg.chime; break;
      case 2: playChime(); break;
      case 3: cfg.lang = (cfg.lang + 1) % LANG_COUNT; break;
      case 4: cfg.motion = cfg.motion == Motion::On ? Motion::Off : Motion::On; break;
      case 5: cfg.batteryDisplay = (BatteryDisplay)(((int)cfg.batteryDisplay + 1) % (int)BatteryDisplay::Count); break;
      case 6: return screenTest();
    }
    return false;
  });
}

// Both entry points arrive with Wi-Fi connected. Only an explicit, fresh
// Ploc tap in this dialog can start a download.
bool offerInstall(const char *latest, const View *status) {
  char current[48], available[48];
  snprintf(current, sizeof current, tr(S_CURRENT_VERSION), fwVersion());
  snprintf(available, sizeof available, "v%s", latest);
  static News news;
  const bool told = otaNews(latest, news);
  // Reading takes longer than recognizing a version number.
  const Confirmation question{S_UPDATE_NEWS, S_UPDATE_NEWS, available, current, S_INSTALL, true, S_NOT_NOW, true,
                              uint16_t(told ? 30 : CONFIRM_S), told ? &news : nullptr};
  View prompt{Screen::Confirm};
  prompt.battPct = uiBattPct;
  prompt.dialog = &question;
  // A scheduled sync right after a cancellation must not start the installation.
  st.lastUpdateCheck = rtcNow();
  waitRelease();  // discard any queued input from the check or calendar sync
  const View *from = status && viewHash(*status) == st.shownHash ? status : nullptr;
  const Answer answer = askConfirmation(prompt, from, status != nullptr);
  if (answer != Answer::Confirm) {
    wifiOff();
    if (status) {
      renderSwap(prompt, false, *status, false);
      st.shownHash = viewHash(*status);
    }
    return answer == Answer::Timeout;
  }

  if (!status && dirty) saveSettings();  // a successful install bypasses menu exit
  static char version[24];
  strlcpy(version, latest, sizeof version);
  drawUpdating(version, 0);
  otaInstall(version, [](int pct) { drawUpdating(version, pct); });  // restarts on success
  wifiOff();
  drawUpdateFailed();
  const bool expired = waitKey((status ? CONFIRM_S : MENU_TIMEOUT_S) * 1000u) == Key::None;
  if (status) {
    epdOff();
    st.shownHash = 0;
  }
  return expired;
}

static bool checkUpdateNow() {
  const char *wait[] = {tr(S_CHECKING)};
  drawLines(tr(S_UPDATES), wait, 1, false);
  char latest[24] = "";
  const bool ok = connectWifi() && otaLatest(latest, sizeof latest);
  const bool newer = ok && otaIsNewer(latest);
  if (newer && !otaIsBad(latest)) return offerInstall(latest);
  wifiOff();
  char cur[48];
  snprintf(cur, sizeof cur, "%s: %s", tr(S_VERSION), fwVersion());
  const Str message = !ok ? S_CHECK_FAILED : newer ? S_UPDATE_FAILED : S_UP_TO_DATE;
  const char *res[] = {tr(message), cur, "", tr(S_PRESS_ANY)};
  drawLines(tr(S_UPDATES), res, 4, false);
  return waitKey() == Key::None;
}

// The numbers in the daily report, kept here even if it is never sent.
static bool diagnosticsScreen() {
  using telemetry::Stat;
  using telemetry::count;
  char l[7][64];
  const unsigned wifi = count(Stat::SyncWifi), dns = count(Stat::SyncDns), tls = count(Stat::SyncTls);
  const unsigned http = count(Stat::SyncHttp), relay = count(Stat::SyncRelay), data = count(Stat::SyncData);
  snprintf(l[0], sizeof l[0], tr(S_DIAG_CRASHES), count(Stat::Panic) + count(Stat::Watchdog) + count(Stat::Brownout));
  snprintf(l[1], sizeof l[1], tr(S_DIAG_SYNCS), count(Stat::SyncOk), wifi + dns + tls + http + relay + data);
  snprintf(l[2], sizeof l[2], "  Wi-Fi %u  DNS %u", wifi, dns);
  snprintf(l[3], sizeof l[3], "  TLS %u  HTTP %u", tls, http);
  snprintf(l[4], sizeof l[4], "  Relay %u  JSON %u", relay, data);
  snprintf(l[5], sizeof l[5], tr(S_DIAG_UPDATES), count(Stat::UpdateFailed) + count(Stat::UpdateRolledBack));
  const char *use = telemetry::batteryUse();
  snprintf(l[6], sizeof l[6], tr(S_DIAG_BATTERY), *use ? use : "--");
  const char *lines[] = {l[0], l[1], l[2], l[3], l[4], l[5], l[6], tr(S_PRESS_ANY)};
  drawLines(tr(S_DIAGNOSTICS), lines, 8, false);
  return waitKey() == Key::None;
}

static bool updateSettings() {
  return settingsGroup(S_UPDATES, [](Row *rows) {
    setRow(rows[0], tr(S_AUTOMATIC), tr(cfg.autoUpdate ? S_ON : S_OFF));
    setRow(rows[1], tr(S_CHECK_NOW), fwVersion());
    setRow(rows[2], tr(S_DIAGNOSTICS));
    if (!telemetry::available()) return 3;
    setRow(rows[3], tr(S_SHARE), tr(telemetry::enabled() ? S_ON : S_OFF));
    return 4;
  }, [](int c) {
    if (c == 0) cfg.autoUpdate = !cfg.autoUpdate;
    if (c == 1) return checkUpdateNow();
    if (c == 2) return diagnosticsScreen();
    if (c == 3) telemetry::setEnabled(!telemetry::enabled());
    return false;
  });
}

// Asked once, the first time the owner opens the menu on a working badge.
// Only a press counts as a yes. Changing it later is under Updates.
static void askToShare(const View *from, bool syncing) {
  const Confirmation question{S_SHARE, S_SHARE_ASK, tr(S_SHARE_WHAT), tr(S_SHARE_WITHOUT), S_YES, false, S_NO};
  View prompt{Screen::Confirm};
  prompt.battPct = uiBattPct;
  prompt.dialog = &question;
  telemetry::setEnabled(askConfirmation(prompt, from, syncing) == Answer::Confirm);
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
      {S_TONES}, {S_GROUP_SCREEN},
      {S_WEATHER, cfg.weatherEnabled && weather::city().name[0] ? weather::city().name :
                  tr(cfg.weatherEnabled ? S_ON : S_OFF)}, {S_W_BACK}
    };
    constexpr int n = sizeof items / sizeof items[0];
    drawCarousel(tr(S_SETTINGS), items, n, cursor, false, step);
    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back) return false;
    if (k == Key::Select) {
      plocMenu(items[cursor].label);
      bool timedOut = false;
      switch (items[cursor].label) {
        case S_GROUP_SYNC: timedOut = syncSettings(); break;
        case S_GROUP_WHICH: timedOut = meetingSettings(); break;
        case S_REMINDERS: timedOut = reminderSettings(); break;
        case S_TONES: timedOut = toneSettings(); break;
        case S_GROUP_SCREEN: timedOut = screenSettings(); break;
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
  const Confirmation question{S_WIFI, S_FORGET_NETWORK, netAt(net).ssid, nullptr, S_FORGET};
  View prompt{Screen::Confirm};
  prompt.dialog = &question;
  prompt.battPct = uiBattPct;
  prompt.choice = 1;  // a double press must never delete a saved network
  const Answer answer = askConfirmation(prompt);
  if (answer == Answer::Confirm) forgetNet(net);
  return answer == Answer::Timeout;
}

// A typo should not send anyone back through the menu.
static SetupResult setUpWifi(SetupStart start) {
  const bool down = wifiDown();
  for (;; start = SetupStart::Retry) {
    const SetupResult result = runWifiSetup(start);
    rejoined |= down && result == SetupResult::Saved;
    if (result != SetupResult::NotJoined) return result;
    // Allow for someone still looking at their phone.
    Confirmation question{S_ADD_WIFI, S_NO_JOIN, netAt(0).ssid, st.lastErr, S_TRY_AGAIN, false, S_KEEP_NET, false, 60};
    View prompt{Screen::Confirm};
    prompt.dialog = &question;
    prompt.battPct = uiBattPct;
    const Answer answer = askConfirmation(prompt);
    if (answer == Answer::Timeout) return SetupResult::TimedOut;
    if (answer == Answer::Cancel) return SetupResult::Cancelled;
  }
}

bool runWifiShortcut(const View *from) {
  openMenuDisplay(from, false);
  rejoined = false;
  setUpWifi(SetupStart::Rejoin);
  closeMenuDisplay();
  input = {};
  return rejoined;
}

static bool wifiMenu() {
  static Row rows[MAX_NETS + 2];
  int cursor = wifiDown() ? netCount() : 0;  // + Add network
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
      if (setUpWifi(SetupStart::New) == SetupResult::TimedOut || rejoined) return true;  // leave the menu to sync
      cursor = n == netCount() ? n : 0;  // a new network comes first
      continue;
    }
    if (k == Key::Select) {
      if (forgetMenu(cursor)) return true;
      continue;
    }
    move(cursor, k, n + 2);
  }
}

// ---------------------------------------------------------------- info + battery
// Measured drain since the cable came off; needs a few % of drop to say anything.
float batteryDrain(int pct) {
  const uint32_t now = rtcNow();
  if (pct < 0 || Serial.isPlugged() || !st.battRefT || now <= st.battRefT) return 0;
  const float hours = (now - st.battRefT) / 3600.0f;
  const int drop = st.battRefPct - pct;
  return drop < 3 || hours < 6 ? 0 : drop / hours * 24;
}

void batteryLife(char *out, size_t n, int pct) {
  const uint32_t now = rtcNow();
  if (pct < 0) { snprintf(out, n, "%s", tr(S_LASTS_NOBATT)); return; }
  if (Serial.isPlugged()) { snprintf(out, n, "%s", tr(S_LASTS_CABLE)); return; }
  if (!st.battRefT || !now || now <= st.battRefT) { snprintf(out, n, "%s", tr(S_LASTS_MEAS)); return; }
  const float perDay = batteryDrain(pct);
  if (!perDay) {
    snprintf(out, n, tr(S_LASTS_MEAS_H), (now - st.battRefT) / 3600.0f);
    return;
  }
  const float days = pct / perDay;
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
  uint8_t alerting;
  const uint8_t total = meetingCount(alerting);
  snprintf(l[3], sizeof l[3], tr(S_MEETINGS_FMT), total, alerting);
  snprintf(l[4], sizeof l[4], "%s", st.lastErr[0] ? st.lastErr : tr(S_NO_ERRORS));
  float full, empty;
  batteryCalInfo(full, empty);
  snprintf(l[5], sizeof l[5], tr(S_SCALE_FMT), empty, full, st.boots);
  snprintf(l[6], sizeof l[6], tr(S_WIFI_FMT), netCount(), st.wifiCached ? netAt(st.netIdx).ssid : tr(S_NONE_IN_USE));
  const char *lines[] = {l[0], l[7], l[1], l[2], l[3], l[4], l[5], l[6]};
  drawLines(tr(S_INFO), lines, 8, false);
  return waitKey() == Key::None;
}

static bool batteryScreen() {
  drawBatteryChart();
  return waitKey() == Key::None;
}

// ---------------------------------------------------------------- main menu
bool runMenu(const View *from, bool syncing) {
  waitRelease();  // ignore the press that woke us
  if (telemetry::shouldAsk()) askToShare(from, syncing);
  bool full = !openMenuDisplay(from, syncing);
  const Settings before = cfg;
  const InactiveHours previous = inactive;
  const String version = String("v") + fwVersion();
  dirty = rejoined = false;
  int cursor = wifiDown() ? 1 : 0, step = 0;  // without a connection, start on Wi-Fi
  for (;;) {
    uint8_t alerting;
    const uint8_t total = meetingCount(alerting);
    char count[12];
    snprintf(count, sizeof count, "%d/%d", alerting, total);
    char pct[12] = "";
    if (uiBattPct >= 0) snprintf(pct, sizeof pct, "%d%%", uiBattPct);
    const MenuItem items[] = {
      {S_MEETINGS, count}, {S_WIFI, wifiDown() ? tr(S_OFFLINE) : st.wifiCached ? netAt(st.netIdx).ssid : nullptr},
      {S_SETTINGS}, {S_UPDATES, tr(cfg.autoUpdate ? S_AUTOMATIC : S_OFF)},
      {S_INFO, version.c_str()}, {S_BATTERY, pct}, {S_EXIT}
    };
    constexpr int n = sizeof items / sizeof items[0];
    drawCarousel(nullptr, items, n, cursor, full, step);
    full = false;

    const Key k = waitKey();
    if (k == Key::None || k == Key::Back) break;
    if (k == Key::Select) {
      plocMenu(items[cursor].label);
      bool timedOut = false;
      switch (items[cursor].label) {
        case S_MEETINGS: timedOut = meetingsMenu(); break;
        case S_WIFI: timedOut = wifiMenu(); break;
        case S_SETTINGS: timedOut = settingsMenu(); break;
        case S_UPDATES: timedOut = updateSettings(); break;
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
  // The main loop will check the new window before connecting.
  if (before.syncMin != cfg.syncMin || previous.from != inactive.from ||
      previous.until != inactive.until || before.weekends != cfg.weekends)
    st.nextSyncAt = cfg.syncMin ? 0 : UINT32_MAX;
  closeMenuDisplay();
  input = {};
  return rejoined;
}
