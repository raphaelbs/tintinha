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

static Key waitKey() {
  const uint32_t t0 = millis(), limit = MENU_TIMEOUT_S * 1000u;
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
    idleUntilKey(spent < limit ? limit - spent : 0);
  }
  return Key::None;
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
      char t[8], text[64];
      fmtTime(e.s, t, sizeof t);
      snprintf(text, sizeof text, "%s %s %s", weekday(e.s), t, e.t);
      setRow(rows[j], text, "", eventAlerts(e) ? 1 : 0);
    }
    setRow(rows[n], "< Back");
    drawList("Meetings", rows, n + 1, cursor, false);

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
static bool settingsMenu() {
  constexpr int N = 12;
  static Row rows[N];
  int cursor = 0;
  for (;;) {
    char b[12];
    snprintf(b, sizeof b, "%d min", cfg.syncMin);
    setRow(rows[0], "Sync every", b);
    snprintf(b, sizeof b, "%d:00", cfg.workStart);
    setRow(rows[1], "Work starts", b);
    snprintf(b, sizeof b, "%d:00", cfg.workEnd);
    setRow(rows[2], "Work ends", b);
    setRow(rows[3], "Weekends", cfg.weekends ? "Sync" : "Off");
    setRow(rows[4], "Show titles", cfg.showTitles ? "On" : "Off");
    setRow(rows[5], "New meetings", cfg.alertNew ? "Alert" : "Ignore");
    setRow(rows[6], "Only me", cfg.alertSolo ? "Alert" : "Ignore");
    setRow(rows[7], "Shown as free", cfg.alertFree ? "Alert" : "Ignore");
    setRow(rows[8], "Chime", cfg.chime ? "On" : "Off");
    setRow(rows[9], "Test chime");
    setRow(rows[10], "Reset choices");
    setRow(rows[11], "< Back");
    drawList("Settings", rows, N, cursor, false);

    const Key k = waitKey();
    if (k == Key::None) return true;
    if (k == Key::Back || (k == Key::Select && cursor == N - 1)) return false;
    if (k == Key::Select) {
      dirty = true;
      switch (cursor) {
        case 0: cfg.syncMin = cfg.syncMin == 15 ? 30 : cfg.syncMin == 30 ? 60 : 15; break;
        case 1: cfg.workStart = cfg.workStart >= 11 ? 6 : cfg.workStart + 1; break;
        case 2: cfg.workEnd = cfg.workEnd >= 22 ? 16 : cfg.workEnd + 1; break;
        case 3: cfg.weekends = !cfg.weekends; break;
        case 4: cfg.showTitles = !cfg.showTitles; break;
        case 5: cfg.alertNew = !cfg.alertNew; break;
        case 6: cfg.alertSolo = !cfg.alertSolo; break;
        case 7: cfg.alertFree = !cfg.alertFree; break;
        case 8: cfg.chime = !cfg.chime; break;
        case 9: playChime(); break;
        case 10: {
          clearChoices();
          const char *l[] = {"Per-meeting choices", "cleared. Defaults apply", "to every meeting again."};
          drawLines("Settings", l, 3, false);
          if (waitKey() == Key::None) return true;
          break;
        }
      }
    }
    move(cursor, k, N);
  }
}

// ---------------------------------------------------------------- Wi-Fi
// Returns true if the menu timed out.
static bool forgetMenu(int net) {
  static Row rows[2];
  char text[48];
  snprintf(text, sizeof text, "Forget %s", netAt(net).ssid);
  setRow(rows[0], text);
  setRow(rows[1], "< Back");
  int cursor = 1;  // start on Back so a double press can't delete
  for (;;) {
    drawList("Wi-Fi", rows, 2, cursor, false);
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
      setRow(rows[i], netAt(i).ssid, st.wifiCached && st.netIdx == i ? "in use" : "");
    setRow(rows[n], n < MAX_NETS ? "+ Add network" : "+ Add (replaces last)");
    setRow(rows[n + 1], "< Back");
    cursor = min(cursor, n + 1);
    drawList("Wi-Fi", rows, n + 2, cursor, false);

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
static void batteryLife(char *out, size_t n, int pct) {
  const uint32_t now = rtcNow();
  if (pct < 0) { snprintf(out, n, "Lasts: no battery"); return; }
  if (Serial.isPlugged()) { snprintf(out, n, "Lasts: on the cable"); return; }
  if (!st.battRefT || !now || now <= st.battRefT) { snprintf(out, n, "Lasts: measuring..."); return; }
  const float hours = (now - st.battRefT) / 3600.0f;
  const int drop = st.battRefPct - pct;
  if (drop < 3 || hours < 6) {
    snprintf(out, n, "Lasts: measuring (%.0fh)", hours);
    return;
  }
  const float days = pct / (drop / hours) / 24.0f;
  if (days >= 2) snprintf(out, n, "Lasts: ~%.0f more days", days);
  else snprintf(out, n, "Lasts: ~%.0f more hours", days * 24);
}

static bool infoScreen() {
  char l[8][48];
  const float v = batteryVolts();
  const int p = batteryPercent(v);
  if (p < 0) snprintf(l[0], sizeof l[0], "Battery: none (USB)");
  else snprintf(l[0], sizeof l[0], "Battery: %.2f V, %d%%", v, p);
  batteryLife(l[7], sizeof l[7], p);
  char t[8];
  if (st.lastSyncOk) {
    fmtTime(st.lastSyncOk, t, sizeof t);
    snprintf(l[1], sizeof l[1], "Last sync: %s %s", weekday(st.lastSyncOk), t);
  } else {
    snprintf(l[1], sizeof l[1], "Last sync: never");
  }
  fmtTime(st.nextSyncAt, t, sizeof t);
  snprintf(l[2], sizeof l[2], "Next sync: %s %s", weekday(st.nextSyncAt), t);
  int alerting = 0;
  for (int i = 0; i < st.n; i++) alerting += eventAlerts(st.ev[i]);
  snprintf(l[3], sizeof l[3], "Meetings: %d, %d alert", st.n, alerting);
  snprintf(l[4], sizeof l[4], "%s", st.lastErr[0] ? st.lastErr : "No errors");
  float full, empty;
  batteryCalInfo(full, empty);
  snprintf(l[5], sizeof l[5], "Scale %.2f-%.2f V, %lu wakes", empty, full, st.boots);
  snprintf(l[6], sizeof l[6], "Wi-Fi: %d saved, %s", netCount(), st.wifiCached ? netAt(st.netIdx).ssid : "none in use");
  const char *lines[] = {l[0], l[7], l[1], l[2], l[3], l[4], l[5], l[6]};
  drawLines("Info", lines, 8, false);
  return waitKey() == Key::None;
}

static bool syncNow() {
  const char *wait[] = {"Connecting to Wi-Fi", "and reading calendar..."};
  drawLines("Sync", wait, 2, false);
  uint32_t now = rtcNow();
  const bool ok = syncCalendar(now);
  char r[48];
  if (ok) snprintf(r, sizeof r, "Done: %d meetings", st.n);
  else snprintf(r, sizeof r, "Failed:");
  const char *res[] = {r, ok ? "" : st.lastErr, "", "Press any button"};
  drawLines("Sync", res, 4, false);
  return waitKey() == Key::None;
}

// ---------------------------------------------------------------- main menu
void runMenu() {
  waitRelease();  // ignore the press that woke us
  epdOn();
  const Settings before = cfg;
  dirty = false;
  static Row rows[6];
  int cursor = 0;
  bool full = true;
  for (;;) {
    int alerting = 0;
    for (int i = 0; i < st.n; i++) alerting += eventAlerts(st.ev[i]);
    char count[12];
    snprintf(count, sizeof count, "%d/%d", alerting, st.n);
    setRow(rows[0], "Meetings", count);
    setRow(rows[1], "Sync now");
    setRow(rows[2], "Wi-Fi", st.wifiCached ? netAt(st.netIdx).ssid : "");
    setRow(rows[3], "Settings");
    setRow(rows[4], "Info");
    setRow(rows[5], "Exit");
    drawList("Menu", rows, 6, cursor, full);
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
        case 5: timedOut = true; break;
      }
      if (timedOut) break;
    }
    move(cursor, k, 6);
  }
  if (dirty) {
    saveSettings();
    LOG("settings saved\n");
  }
  // Schedule or work-hour changes: re-plan from a fresh sync right away.
  if (memcmp(&before, &cfg, sizeof cfg) != 0) st.nextSyncAt = 0;
  epdOff();
}
