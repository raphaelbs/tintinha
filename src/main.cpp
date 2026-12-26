// Meeting Badge: Google Calendar status on a Waveshare ESP32-S3-ePaper-1.54 (V2).
//
// Every wake is short: read the time from the PCF85063, sync the calendar over
// Wi-Fi only when due, redraw only if the screen content changed, then deep
// sleep until the next timeline tick, reminder, meeting boundary or sync.
//
// Buttons while asleep:  Plic (top, BOOT)    = open the menu
//                                              Hold it ~1 s to stay awake for flashing
//                        Ploc (bottom, PWR)  = end the current meeting or sync if free,
//                                              or set up Wi-Fi if the badge can't connect
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <sys/time.h>

#include "app.h"
#include "google_roots.h"
#include "pcf85063.h"
constexpr uint32_t MAGIC = 0xBAD6E00B;  // bump when State changes layout

RTC_DATA_ATTR State st;
RTC_NOINIT_ATTR BattLog hist;
constexpr uint32_t HIST_MAGIC = 0xBA77104A ^ sizeof(BattLog);

static uint32_t histSum() {
  uint32_t s = hist.magic ^ hist.n;
  const uint8_t *b = (const uint8_t *)hist.p;
  for (size_t i = 0; i < sizeof hist.p; i++) s = s * 31 + b[i];
  return s;
}
Settings cfg;
InactiveHours inactive;
static PCF85063 rtc;
static bool rtcOk = false;

// ---------------------------------------------------------------- settings + meeting choices (NVS)
struct Choice {
  uint32_t key;
  uint8_t on;
};
constexpr int MAX_CHOICES = 96;
static Choice choices[MAX_CHOICES];
static uint8_t nChoices = 0;
static Preferences prefs;

static void loadSettings() {
  prefs.begin("badge", true);
  Settings s;
  // Settings saved by an older firmware are shorter: the newer fields keep their defaults.
  const size_t len = prefs.getBytesLength("cfg");
  if (len >= 2 && len <= sizeof s && prefs.getBytes("cfg", &s, len) == len && s.version == Settings().version)
    cfg = s;
  if (cfg.reminders.count > MAX_REMINDERS) cfg.reminders = ReminderSettings{};
  if (cfg.reminderTone >= Ringtone::Count) cfg.reminderTone = Ringtone::Drops;
  if (cfg.meetingTone >= Ringtone::Count) cfg.meetingTone = Ringtone::Call;
  cfg.meetingTone = savedStart(cfg.meetingTone);
  // Door sign hid titles independently of the switch. Keep them private
  // until the user turns them on. Save the normalized bytes on the next edit.
  if (cfg.legacyTheme == 2) cfg.showTitles = false;
  const uint8_t effect = static_cast<uint8_t>(cfg.motion);
  const bool animated = effect <= 1 || cfg.motion == Motion::On;  // old Ink, Spin or 3D drop
  cfg.motion = cfg.legacyTheme <= 2 && animated ? Motion::On : Motion::Off;
  cfg.legacyTheme = Settings{}.legacyTheme;
  if (cfg.batteryDisplay >= BatteryDisplay::Count) cfg.batteryDisplay = Settings{}.batteryDisplay;
  if (cfg.weatherEnabled != 1) cfg.weatherEnabled = 0;
  inactive = {};
  InactiveHours saved;
  if (prefs.getBytesLength("inactive") == sizeof saved &&
      prefs.getBytes("inactive", &saved, sizeof saved) == sizeof saved &&
      saved.from < 1440 && saved.until < 1440) {
    inactive = saved;
  } else if ((cfg.workStart != Settings{}.workStart || cfg.workEnd != Settings{}.workEnd) &&
             cfg.workStart >= 6 && cfg.workStart <= 11 && cfg.workEnd >= 16 && cfg.workEnd <= 22) {
    // An old custom active window becomes its complementary sleep interval.
    inactive = {uint16_t(cfg.workEnd * 60), uint16_t(cfg.workStart * 60)};
  }
  nChoices = prefs.getBytes("choices", choices, sizeof choices) / sizeof(Choice);
  prefs.end();
}

void saveSettings() {
  prefs.begin("badge", false);
  Settings s = cfg;
  s.meetingTone = savedStart(cfg.meetingTone);
  prefs.putBytes("cfg", &s, sizeof s);
  prefs.putBytes("inactive", &inactive, sizeof inactive);
  prefs.putBytes("choices", choices, nChoices * sizeof(Choice));
  prefs.end();
}

static int findChoice(uint32_t key) {
  for (int i = 0; i < nChoices; i++)
    if (choices[i].key == key) return i;
  return -1;
}

bool hasChoice(uint32_t key) { return findChoice(key) >= 0; }

// Most recent choices live at the end; the oldest is dropped when full.
void setChoice(uint32_t key, bool on) {
  int i = findChoice(key);
  if (i < 0 && nChoices == MAX_CHOICES) i = 0;
  if (i >= 0) {
    memmove(&choices[i], &choices[i + 1], (nChoices - i - 1) * sizeof(Choice));
    nChoices--;
  }
  choices[nChoices++] = {key, (uint8_t)on};
}

void clearChoices() { nChoices = 0; }

bool eventAlerts(const Event &e) {
  const int i = findChoice(e.k);
  if (i >= 0) return choices[i].on;
  return cfg.alertNew && (cfg.alertSolo || e.g > 0) && (cfg.alertFree || !e.f);
}

// The relay identifies one occurrence by (series key, start). Keep the last
// calendar's worth of confirmed IDs in NVS, separate from series preferences.
// Removing matches from the cache also cancels their alarms and menu rows.
static void filterEndedMeetings(const Event *justEnded = nullptr) {
  struct Occurrence { uint32_t key, start; };
  Occurrence ended[MAX_EVENTS];
  int count = 0;
  const bool opened = prefs.begin("badge", justEnded == nullptr);
  if (opened && prefs.isKey("ended"))
    count = prefs.getBytes("ended", ended, sizeof ended) / sizeof(Occurrence);
  if (justEnded) {
    if (count == MAX_EVENTS) {
      memmove(ended, ended + 1, (MAX_EVENTS - 1) * sizeof(Occurrence));
      count--;
    }
    ended[count++] = {justEnded->k, justEnded->s};
    const size_t bytes = count * sizeof(Occurrence);
    if (!opened || prefs.putBytes("ended", ended, bytes) != bytes)
      LOG("could not persist ended meeting\n");
  }
  if (opened) prefs.end();
  if (!count) return;
  int kept = 0;
  for (int i = 0; i < st.n; i++) {
    const Event &event = st.ev[i];
    int j = 0;
    while (j < count && (ended[j].key != event.k || ended[j].start != event.s)) j++;
    if (j == count) st.ev[kept++] = event;
  }
  st.n = kept;
}

// ---------------------------------------------------------------- text
// Drops a UTF-8 sequence cut short at the end of the string.
void utf8Trim(char *s) {
  size_t n = strlen(s), i = n;
  while (i > 0 && ((uint8_t)s[i - 1] & 0xC0) == 0x80) i--;  // continuation bytes
  if (i == 0) return;
  const uint8_t lead = s[i - 1];
  const size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
  if (n - (i - 1) < need) s[i - 1] = 0;
}

const char *eventTitle(const Event &e) { return e.t[0] ? e.t : tr(S_NO_TITLE); }

// ---------------------------------------------------------------- time
static uint32_t toLocal(uint32_t utc) { return utc + st.tz * 60; }

void fmtTime(uint32_t utc, char *out, size_t n) {
  const unsigned sod = toLocal(utc) % 86400;
  snprintf(out, n, "%02u:%02u", sod / 3600, sod / 60 % 60);
}

const char *weekday(uint32_t utc) { return dayName((toLocal(utc) / 86400 + 4) % 7); }

const char *dayLabel(uint32_t utc, uint32_t now) {
  const int32_t d = toLocal(utc) / 86400, today = toLocal(now) / 86400;
  if (d == today) return "";
  if (d == today + 1) return tr(S_TOMORROW);
  return weekday(utc);
}

static bool isWorkday(int32_t localDay) {
  const int wd = (localDay + 4) % 7;
  return cfg.weekends || (wd != 0 && wd != 6);
}

// Earliest permitted calendar sync at or after a UTC timestamp. A daytime
// nap has two active windows. An overnight interval can end on a weekend.
static uint32_t nextSyncWindow(uint32_t utc) {
  uint32_t local = toLocal(utc);
  for (int k = 0; k < 8; ++k) {
    const uint32_t day = local / 86400;
    const unsigned minute = local % 86400 / 60;
    if (isWorkday(day)) {
      if (!inactive.contains(minute)) return local - st.tz * 60;
      if (minute < inactive.until) return day * 86400 + inactive.until * 60 - st.tz * 60;
    }
    local = (day + 1) * 86400;
  }
  return utc + 86400;
}

uint32_t rtcNow() {
  uint32_t now = 0;
  return rtcOk && rtc.readEpoch(now) ? now : 0;
}

// ---------------------------------------------------------------- hardware
enum class Wake { PowerOn, Timer, RtcAlarm, Plic, Ploc };

static Wake wakeCause() {
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_TIMER: return Wake::Timer;
    case ESP_SLEEP_WAKEUP_EXT1: {
      const uint64_t m = esp_sleep_get_ext1_wakeup_status();
      if (m & (1ULL << PIN_PLIC)) return Wake::Plic;
      if (m & (1ULL << PIN_PLOC)) return Wake::Ploc;
      return Wake::RtcAlarm;
    }
    default: return Wake::PowerOn;
  }
}

float batteryVolts() {
  analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);
  uint32_t mv = 0;
  analogReadMilliVolts(PIN_BAT_ADC);  // first sample after wake is often off
  for (int i = 0; i < 16; i++) {
    mv += analogReadMilliVolts(PIN_BAT_ADC);
    delayMicroseconds(200);
  }
  return mv / 16 * 2 / 1000.0f;
}

// ---------------------------------------------------------------- battery calibration
// The board can't measure current, so there is no real fuel gauge. Instead the
// voltage scale calibrates itself, the way many open-source trackers and handhelds do:
//  - 100% = the highest resting voltage seen on battery after a long charge
//    (moves 30% of the way toward each new observation; jumps up at once).
//  - 0%   = the lowest voltage seen before the battery last ran flat. The badge
//    can't see the moment it dies, so it saves its lowest reading as it goes
//    (only when it drops another 0.02 V, to spare the flash) and adopts it after
//    the next power-up that shows the battery had died (the RTC lost its time).
// Both live in flash and survive resets. Defaults are typical for a Li-ion cell.
static float calFull = 4.15f, calEmpty = 3.40f;
constexpr float CAL_FULL_MIN = 4.00f, CAL_FULL_MAX = 4.20f, CAL_EMPTY_MIN = 3.20f, CAL_EMPTY_MAX = 3.60f;

static void loadBatteryCal() {
  prefs.begin("badge", true);
  calFull = constrain(prefs.getFloat("vFull", 4.15f), CAL_FULL_MIN, CAL_FULL_MAX);
  calEmpty = constrain(prefs.getFloat("vEmpty", 3.40f), CAL_EMPTY_MIN, CAL_EMPTY_MAX);
  prefs.end();
}

static void putCal(const char *key, float v) {
  prefs.begin("badge", false);
  prefs.putFloat(key, v);
  prefs.end();
}

void batteryCalInfo(float &full, float &empty) { full = calFull, empty = calEmpty; }

// Called once per wake with the raw reading.
static void learnBattery(float v, bool plugged, bool batteryDied, uint32_t now) {
  if (v < 2.5f) return;  // no battery
  prefs.begin("badge", true);
  float low = prefs.getFloat("vLow", 9.0f);
  prefs.end();

  if (batteryDied && low < 3.80f) {  // ran flat since the last discharge we watched
    calEmpty = constrain(0.7f * calEmpty + 0.3f * low, CAL_EMPTY_MIN, CAL_EMPTY_MAX);
    putCal("vEmpty", calEmpty);
    LOG("battery: learned empty = %.2f V (last seen %.2f V)\n", calEmpty, low);
  }
  if (plugged || batteryDied) {
    if (low != 9.0f) putCal("vLow", 9.0f);  // a new discharge starts
    if (plugged && !st.plugSince) st.plugSince = now ? now : 1;
    return;
  }
  // On battery.
  if (st.plugSince) {  // just came off the cable
    const bool longCharge = now && st.plugSince > 1 && now - st.plugSince >= 3 * 3600;
    st.plugSince = 0;
    if (longCharge && v >= CAL_FULL_MIN) {
      calFull = constrain(0.7f * calFull + 0.3f * v, CAL_FULL_MIN, CAL_FULL_MAX);
      putCal("vFull", calFull);
      LOG("battery: learned full = %.2f V\n", calFull);
    }
  }
  if (v > calFull + 0.01f && v <= CAL_FULL_MAX) {  // a fuller cell than we thought
    calFull = v;
    putCal("vFull", calFull);
  }
  if (v < low - 0.02f) putCal("vLow", v);
}

// Typical Li-ion resting-voltage curve, stretched onto the learned empty..full range.
int batteryPercent(float v) {
  if (v < 2.5f) return -1;  // no battery (USB only)
  static const float V[] = {3.40f, 3.50f, 3.60f, 3.65f, 3.70f, 3.75f, 3.80f, 3.90f, 4.00f, 4.08f, 4.15f};
  static const int P[] = {0, 5, 12, 20, 30, 40, 50, 65, 78, 90, 100};
  v = V[0] + (v - calEmpty) * (V[10] - V[0]) / (calFull - calEmpty);
  if (v <= V[0]) return 0;
  for (int i = 1; i < 11; i++)
    if (v <= V[i]) return P[i - 1] + (int)((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
  return 100;
}

static void initPins() {
  for (int p : {PIN_VBAT_HOLD, PIN_EPD_PWR, PIN_AUDIO_PWR, PIN_LED}) gpio_hold_dis((gpio_num_t)p);
  pinMode(PIN_VBAT_HOLD, OUTPUT);
  digitalWrite(PIN_VBAT_HOLD, HIGH);  // latch battery power first thing
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);         // LED on = awake
  pinMode(PIN_AUDIO_PWR, OUTPUT);
  digitalWrite(PIN_AUDIO_PWR, HIGH);  // audio off
  pinMode(PIN_EPD_PWR, OUTPUT);
  digitalWrite(PIN_EPD_PWR, HIGH);    // panel off until needed
  for (int p : {PIN_BTN_BOOT, PIN_BTN_PWR, PIN_RTC_INT}) {
    rtc_gpio_deinit((gpio_num_t)p);
    pinMode(p, INPUT_PULLUP);
  }
}

// ---------------------------------------------------------------- calendar sync
void setErr(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(st.lastErr, sizeof st.lastErr, fmt, ap);
  va_end(ap);
  utf8Trim(st.lastErr);
  LOG("error: %s\n", st.lastErr);
}

// `why` is a category for the diagnostics. The message itself can hold a calendar ID.
using telemetry::Stat;
static bool fetchCalendar(uint32_t &serverNow, Stat &why) {
  why = Stat::SyncHttp;
  WiFiClientSecure client;
  client.setCACert(GOOGLE_ROOT_CAS);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);  // script.google.com -> googleusercontent.com
  http.setTimeout(30000);  // Apps Script cold starts can take 10-20 s
  const String url = String(calendarUrl()) + "&h=" + FETCH_HOURS;
  if (!http.begin(client, url)) {
    setErr("%s", tr(S_E_BAD_LINK));
    return false;
  }
  // Some hotspots hand out a DNS server that doesn't answer: fall back to public DNS.
  IPAddress relayIp;
  if (!WiFi.hostByName("script.google.com", relayIp) || relayIp == IPAddress(0, 0, 0, 0)) {
    LOG("DNS from %s failed, switching to 1.1.1.1 / 8.8.8.8\n", WiFi.dnsIP().toString().c_str());
    WiFi.setDNS(IPAddress(1, 1, 1, 1), IPAddress(8, 8, 8, 8));
    if (!WiFi.hostByName("script.google.com", relayIp) || relayIp == IPAddress(0, 0, 0, 0)) {
      setErr("%s", tr(S_E_NO_NET_WIFI));
      why = Stat::SyncDns;
      http.end();
      return false;
    }
  }
  const uint32_t t0 = millis();
  int code = http.GET();
  if (code < 0) {  // network hiccup or cold start: one more try
    char tls[80] = "";
    client.lastError(tls, sizeof tls);
    IPAddress ip;
    const bool dns = WiFi.hostByName("script.google.com", ip);
    LOG("GET failed (%d) after %lums, dns=%s tls='%s', retrying\n", code, millis() - t0,
        dns ? ip.toString().c_str() : "FAILED", tls);
    http.end();
    delay(2000);
    http.begin(client, url);
    code = http.GET();
  }
  if (code != HTTP_CODE_OK) {
    char tls[80] = "";
    client.lastError(tls, sizeof tls);
    IPAddress ip;
    if (code < 0 && (!WiFi.hostByName("script.google.com", ip) || ip == IPAddress(0, 0, 0, 0)))
      setErr("%s", tr(S_E_DNS)), why = Stat::SyncDns;
    else if (code < 0 && tls[0]) setErr("TLS: %s", tls), why = Stat::SyncTls;
    else setErr(code < 0 ? "HTTPS failed (%d)" : "HTTP %d", code);
    http.end();
    return false;
  }
  const String body = http.getString();
  http.end();
  LOG("relay %d bytes in %lums\n", body.length(), millis() - t0);

  JsonDocument doc;
  why = Stat::SyncData;
  if (deserializeJson(doc, body)) {
    setErr("%s", body.startsWith("<") ? tr(S_E_HTML) : "Bad JSON");
    return false;
  }
  if (doc["error"].is<const char *>()) {
    setErr("Relay: %s", doc["error"].as<const char *>());
    why = Stat::SyncRelay;
    return false;
  }
  serverNow = doc["now"] | 0;
  if (serverNow < 1735689600) {  // 2025-01-01
    setErr("Relay sent no time");
    return false;
  }
  st.tz = doc["tz"] | 0;
  // The relay returns current and future events only. Retain the last hour
  // in spare slots, never displacing a newly downloaded meeting. Copy back
  // to front in place to avoid a second calendar on the ESP32 stack.
  int history = MAX_EVENTS;
  for (int i = st.n - 1; i >= 0; --i) {
    const Event &e = st.ev[i];
    if (e.e <= serverNow && serverNow - e.e < AGENDA_HISTORY_S) st.ev[--history] = e;
  }
  st.n = 0;
  for (JsonObject o : doc["ev"].as<JsonArray>()) {
    if (st.n >= MAX_EVENTS) break;
    Event &ev = st.ev[st.n++];
    ev.s = o["s"].as<uint32_t>();
    ev.e = o["e"].as<uint32_t>();
    ev.k = o["k"].as<uint32_t>();  // keys use all 32 bits: `| 0` would turn half of them into 0
    ev.g = o["g"] | 0;
    ev.f = o["f"] | 0;
    strlcpy(ev.t, o["t"] | "", sizeof ev.t);
    utf8Trim(ev.t);  // never end in half a character
  }
  // Merge in start order so a sync does not change the drawing order
  // (or its hash) just because a meeting moved into history.
  for (int i = max<int>(history, st.n); i < MAX_EVENTS; ++i) {
    const Event past = st.ev[i];  // insertion may overwrite this slot
    int j = 0;
    while (j < st.n && (st.ev[j].k != past.k || st.ev[j].s != past.s)) ++j;
    if (j < st.n) continue;
    while (j > 0 && st.ev[j - 1].s > past.s) {
      st.ev[j] = st.ev[j - 1];
      --j;
    }
    st.ev[j] = past;
    ++st.n;
  }
  filterEndedMeetings();
  LOG("%d events, tz %d\n", st.n, st.tz);
  return true;
}

static void scheduleNextSync(uint32_t now, bool ok) {
  if (!cfg.syncMin) {
    st.nextSyncAt = UINT32_MAX;
    return;
  }
  const uint32_t delay = ok ? cfg.syncMin * 60u
                            : min<uint32_t>(RETRY_BASE_S << min<int>(st.fails - 1, 5), RETRY_MAX_S);
  // An explicit Ploc sync can happen at any time. Once we have a clock and
  // calendar, scheduled retries also respect the inactive window.
  if (!st.lastSyncOk || !now) st.nextSyncAt = now + delay;
  else {
    const uint32_t active = nextSyncWindow(now);
    st.nextSyncAt = active > now ? active : nextSyncWindow(now + delay);
  }
}

// All three consumers (screen, sound and OTA) honor the same meeting choices.
static View calendarView(uint32_t now) {
  View v;
  v.now = now;
  for (int i = 0; i < st.n; i++) {
    const Event &e = st.ev[i];
    if (!eventAlerts(e)) continue;
    if (e.s <= now && now < e.e) {
      if (!v.cur) v.cur = &e;
    } else if (e.s > now) {
      if (!v.next) v.next = &e;
      v.reminders.consider(cfg.reminders, now, e.s);
    }
  }
  if (!rtcOk || st.lastSyncOk == 0) v.screen = Screen::NoData;
  else v.screen = v.cur ? Screen::Busy : Screen::Free;
  return v;
}

// Once a day after a good sync: install a newer firmware from GitHub, if the user
// allows it, the battery can take it, and no meeting is on right now.
static void progressScreen(int pct);
static char updVersion[24];

static bool updateWindow(uint32_t now) {
  if (!uiCharging && uiBattPct >= 0 && uiBattPct < 30) return false;
  const View v = calendarView(now);
  return !v.cur && !v.reminders.start && v.reminders.nextAt > now + 60 &&
         (!v.next || v.next->s > now + 60);
}

static void autoUpdate(uint32_t now) {
  if (!cfg.autoUpdate || (st.lastUpdateCheck && now - st.lastUpdateCheck < 20 * 3600)) return;
  if (!updateWindow(now)) return;
  st.lastUpdateCheck = now;
  if (!otaLatest(updVersion, sizeof updVersion) || !otaIsNewer(updVersion) || otaIsBad(updVersion)) return;
  progressScreen(0);
  otaInstall(updVersion, progressScreen);  // restarts on success
  st.shownHash = 0;                       // failed: redraw over the progress screen
}

static void progressScreen(int pct) {
  drawUpdating(updVersion, pct);
}

// Optional requests borrow the calendar connection. Let due or imminent alerts go first.
static bool quietFor(uint32_t now, uint32_t seconds) {
  const View v = calendarView(now);
  const bool starting = v.cur && now - v.cur->s < 180 && st.chimedFor != (v.cur->k ^ v.cur->s);
  return !starting && !v.reminders.start && v.reminders.nextAt > now + seconds &&
         (!v.next || v.next->s > now + seconds);
}

// Plic pressed while we're busy (syncing): open the menu once the sync is done.
static volatile bool menuPressed = false;
static void IRAM_ATTR onPlic() { menuPressed = true; }

// A short Ploc tap checks on the existing connection, even if automatic
// installs are off. Only a pending offer leaves the radio on for the caller.
static bool syncCalendar(uint32_t &now, bool manualTap) {
  bool offer = false;
  bool ok = false;
  uint32_t serverNow = 0;
  Stat why = Stat::SyncWifi;
  if (!calendarUrl()) {
    setErr("%s", tr(S_E_NO_LINK));
  } else if (connectWifi() && fetchCalendar(serverNow, why)) {
    ok = true;
    telemetry::note(Stat::SyncOk);
    now = serverNow + 1;
    rtcOk = rtc.setEpoch(now) || rtcOk;
    timeval tv = {(time_t)now, 0};
    settimeofday(&tv, nullptr);
    st.lastSyncOk = now;
    st.fails = 0;
    st.lastErr[0] = 0;
    // Before an update, which restarts the badge. Someone who tapped Ploc is
    // waiting, so only a badge that never syncs by itself reports then.
    if ((!manualTap || !cfg.syncMin) && !menuPressed && !otaOnProbation() && telemetry::due(now) && quietFor(now, 60)) {
      telemetry::send(now);
      const uint32_t after = rtcNow();
      if (after) now = after;
    }
    if (!manualTap) {
      autoUpdate(now);
    } else if (otaLatest(updVersion, sizeof updVersion, 4000)) {
      offer = otaIsNewer(updVersion) && !otaIsBad(updVersion);
      if (!offer) st.lastUpdateCheck = now;
    }
    // Weather failures stay independent of calendar errors.
    if (cfg.weatherEnabled && quietFor(now, 30)) weather::refresh(now);
  } else {
    telemetry::note(why);
  }
  if (!offer) wifiOff();
  if (!ok) st.fails = min<int>(st.fails + 1, 20);
  scheduleNextSync(now, ok);
  return offer;
}

// ---------------------------------------------------------------- sleep
[[noreturn]] static void sleepUntil(uint32_t now, uint32_t wakeAt, bool buttonsOnly) {
  otaMarkGood();  // a new firmware that got this far works: keep it
  uint64_t mask = (1ULL << PIN_BTN_BOOT) | (1ULL << PIN_BTN_PWR);
  if (!buttonsOnly) {
    const uint32_t delta = wakeAt > now ? wakeAt - now : 15;
    if (rtcOk && rtc.setAlarm(wakeAt + 1)) {
      mask |= 1ULL << PIN_RTC_INT;
      // Backup in case the alarm is missed; the ESP32's own clock can drift a few %.
      esp_sleep_enable_timer_wakeup((uint64_t)(delta + max<uint32_t>(60, delta / 10)) * 1000000ULL);
    } else {
      esp_sleep_enable_timer_wakeup((uint64_t)delta * 1000000ULL);
    }
    LOG("sleep %lus (wake by %s)\n", delta, rtcOk ? "RTC alarm" : "timer");
  } else {
    rtc.disableAlarm();
    LOG("sleep until a button press\n");
  }

  for (int p : {PIN_BTN_BOOT, PIN_BTN_PWR, PIN_RTC_INT}) {
    rtc_gpio_init((gpio_num_t)p);
    rtc_gpio_set_direction((gpio_num_t)p, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_en((gpio_num_t)p);
    rtc_gpio_pulldown_dis((gpio_num_t)p);
  }
  esp_sleep_enable_ext1_wakeup(mask, ESP_EXT1_WAKEUP_ANY_LOW);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // keeps pull-ups alive

  epdOff();
  digitalWrite(PIN_AUDIO_PWR, HIGH);
  digitalWrite(PIN_LED, HIGH);  // LED off = deep sleep
  for (int p : {PIN_EPD_PWR, PIN_AUDIO_PWR, PIN_VBAT_HOLD, PIN_LED}) gpio_hold_en((gpio_num_t)p);
  gpio_deep_sleep_hold_en();
  Serial.flush();
  esp_deep_sleep_start();
}

// ---------------------------------------------------------------- Tintinha
// Meetings in a row (gaps of 10 min or less) up to and including `e`.
static int meetingsInARow(const Event &e) {
  int n = 1;
  const Event *c = &e;
  for (bool found = true; found && n < 10;) {
    found = false;
    for (int i = 0; i < st.n; i++) {
      const Event &p = st.ev[i];
      if (&p != c && eventAlerts(p) && p.s < c->s && p.e <= c->s && p.e + 600 >= c->s) {
        c = &p, n++, found = true;
        break;
      }
    }
  }
  return n;
}

static Mood petMood(const View &v) {
  const uint32_t local = toLocal(v.now);
  if (v.cur) return meetingsInARow(*v.cur) >= 3 ? Mood::Tired : Mood::Focus;
  if (!v.reminders.start && v.duringRest()) return Mood::Sleep;
  if (v.stale) return Mood::Sick;
  if (v.battPct >= 0 && v.battPct < 20 && !uiCharging) return Mood::Hungry;
  if (v.battPct >= 0 && v.battPct < 90 && uiCharging) return Mood::Eating;
  if (v.holiday.name) return Mood::Holiday;
  if ((local / 86400 + 4) % 7 == 5 && local % 86400 >= 16 * 3600) return Mood::Party;  // Friday afternoon
  if (!v.featured() || v.next->s >= v.now + 2 * 3600) return Mood::Happy;
  return Mood::Normal;
}

// ---------------------------------------------------------------- main
// The Wi-Fi setup also asks for the calendar link. A failed request to it leaves the network cached: that is not a Wi-Fi problem.
bool wifiDown() { return !netCount() || !hasCalendar() || (st.fails && !st.wifiCached); }

static View buildView(uint32_t now, int battPct, float vbat) {
  View v = calendarView(now);
  v.battPct = battPct;
  v.lowBatt = battPct >= 0 && vbat < LOW_BATT_V;
  v.stale = cfg.syncMin && st.lastSyncOk && now > st.lastSyncOk + STALE_AFTER_MIN * 60u &&
            (st.fails || nextSyncWindow(now) == now);  // scheduled pauses are intentional
  v.wifiDown = v.screen != Screen::Busy && wifiDown();  // during a meeting Ploc can end it
  v.conditions = weather::at(now);
  v.period = weather::period(toLocal(now) % 86400 / 3600, v.conditions);
  holidayOn(toLocal(now) / 86400, v.holiday);
  v.mood = petMood(v);
  return v;
}

enum class StatusChange { Idle, Tap, SyncStart, SyncEnd };

static const View *shownView(const View &v, uint32_t hash, float vbat, View &previous) {
  if (!st.shownHash) return nullptr;
  if (hash == st.shownHash) return &v;
  if (v.now < 86400 || st.shownMinute >= 1440 || st.shownSecond >= 60) return nullptr;
  // The last frame can be several minutes old. Its event list, temperature
  // or battery may have changed since then. Never guess at the old pixels.
  uint32_t at = v.now - v.now % 86400 + st.shownMinute * 60 + st.shownSecond;
  if (at > v.now) at -= 86400;
  previous = buildView(at, v.battPct, vbat);
  if (viewHash(previous) == st.shownHash) return &previous;
  // Wi-Fi may have dropped or come back in this wake.
  previous.wifiDown = !previous.wifiDown;
  return viewHash(previous) == st.shownHash ? &previous : nullptr;
}

static void remember(const View &v, uint32_t hash) {
  st.shownHash = hash;
  st.shownMinute = v.now / 60 % 1440;
  st.shownSecond = v.now % 60;
}

static void showStatus(const View &v, float vbat, StatusChange change) {
  const uint32_t h = viewHash(v);
  const bool syncing = change == StatusChange::SyncStart || change == StatusChange::Tap;
  if (syncing) uiTapped = change == StatusChange::Tap;
  View previous{};
  const View *from = shownView(v, h, vbat, previous);
  // The sleepy scene is a full illustration, not an icon animation.
  if (change == StatusChange::Tap && !v.duringRest()) {
    renderSyncStart(from, v);
  } else if (from) {
    if (from != &v || change != StatusChange::Idle)
      renderSwap(*from, change == StatusChange::SyncEnd, v, syncing);
  } else {
    uiSyncing = syncing;
    render(v);
    uiSyncing = false;
  }
  remember(v, h);
}

// Returns true if Wi-Fi is back and a sync should follow.
static bool openMenu(uint32_t &now, int battPct, float vbat, bool syncing, bool wifiSetup = false) {
  const View status = buildView(now, battPct, vbat);
  View previous{};
  const View *from = shownView(status, viewHash(status), vbat, previous);
  const bool joined = wifiSetup ? runWifiShortcut(from) : runMenu(from, syncing);
  st.shownHash = 0;  // the menu left no status on the panel
  uiCharging = Serial.isPlugged();  // right after the wake a computer may not have answered yet
  if (rtcOk) now = rtcNow();
  return joined;
}

// Called only after the wake press has been released. A timeout or cancel
// restores the live schedule, even if meetings changed while we were asking.
static bool askToEndMeeting(uint32_t &now, int battPct, float vbat) {
  const View before = buildView(now, battPct, vbat);
  if (before.screen != Screen::Busy) return false;
  const Event target = *before.cur;  // filtering can move the cached events
  char from[8], to[8], hours[20];
  fmtTime(target.s, from, sizeof from);
  fmtTime(target.e, to, sizeof to);
  snprintf(hours, sizeof hours, "%s - %s", from, to);
  const Confirmation question{S_MEETINGS, S_MEETING_OVER, hours, cfg.showTitles ? eventTitle(target) : nullptr};
  View prompt{Screen::Confirm};
  prompt.dialog = &question;
  prompt.battPct = battPct;
  View previous{};
  const View *shown = shownView(before, viewHash(before), vbat, previous);
  const bool confirmed = askConfirmation(prompt, shown, false, target.e) == Answer::Confirm;
  const uint32_t after = rtcNow();
  if (after) now = after;
  if (confirmed && target.s <= after && after < target.e) filterEndedMeetings(&target);

  const View result = buildView(now, battPct, vbat);
  renderSwap(prompt, false, result, false);
  remember(result, viewHash(result));
  return true;
}

static void playAlerts(const View &v) {
  if (v.screen == Screen::NoData) return;
  // Consume even a silent reminder. A simultaneous start gets the meeting tone.
  const bool due = v.reminders.takeDue(v.now, st.lastReminderAt);
  if (cfg.chime && v.cur && v.now - v.cur->s < 180 && st.chimedFor != (v.cur->k ^ v.cur->s)) {
    st.chimedFor = v.cur->k ^ v.cur->s;
    playChime();
  } else if (due && cfg.reminders.sound) {
    playChime(Chime::Reminder);
  }
}

// The menu uses light sleep, so the normal deep-sleep alarm isn't armed.
// Wake for either kind of alert without closing the user's menu.
uint32_t menuAlertDelayMs() {
  const bool reminders = cfg.reminders.count && cfg.reminders.sound;
  if (!st.lastSyncOk || (!reminders && !cfg.chime)) return UINT32_MAX;
  const uint32_t now = rtcNow();
  if (!now) return UINT32_MAX;
  const View v = calendarView(now);
  playAlerts(v);
  uint32_t next = reminders ? v.reminders.nextAt : UINT32_MAX;
  if (cfg.chime && v.next) next = min(next, v.next->s);
  return next > now + MENU_TIMEOUT_S ? UINT32_MAX : (next - now) * 1000u;
}

// Holding Plic on wake keeps the badge awake so a computer can flash it.
static void usbMode(uint32_t &now, int battPct, float vbat) {
  View m{Screen::Maintenance};
  m.battPct = battPct;
  const View status = buildView(now, battPct, vbat);
  View previous{};
  if (const View *from = shownView(status, viewHash(status), vbat, previous)) renderSwap(*from, false, m, false);
  else render(m);
  st.shownHash = 0;
  // The hold that got here must end before a new press can leave early.
  const auto down = [] { return digitalRead(PIN_PLIC) == LOW || digitalRead(PIN_PLOC) == LOW; };
  const uint32_t t0 = millis();
  bool held = down();
  uint32_t heldAt = t0;
  while (millis() - t0 < MAINTENANCE_S * 1000u) {
    if (!down()) {
      if (held && millis() - heldAt >= 50) held = false;  // past any contact bounce
    } else if (held) {
      heldAt = millis();
    } else {
      waitRelease();
      break;
    }
    delay(10);
  }
  if (rtcOk) now = rtcNow();
}

void setup() {
  initPins();
  Serial.begin(115200);
  const Wake wake = wakeCause();
  const bool button = wake == Wake::Plic || wake == Wake::Ploc;
  if (wake == Wake::PowerOn) {  // a button press never waits for USB logs
    const uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 1500) delay(10);
  }

  if (st.magic != MAGIC) {
    memset(&st, 0, sizeof st);
    st.magic = MAGIC;
    st.lastBatt = -1;
  }
  st.boots++;
  loadSettings();
  telemetry::begin();
  otaBootCheck();
  loadNetworks();
  weather::load();

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  uint32_t now = 0;
  const bool rtcPresent = rtc.begin();
  rtcOk = rtcPresent && rtc.readEpoch(now);
  if (rtcPresent) rtc.disableAlarm();  // clears the flag that holds INT low
  if (rtcOk) {
    timeval tv = {(time_t)now, 0};
    settimeofday(&tv, nullptr);
  }

  const float vbat = batteryVolts();
  delay(5);  // let the USB peripheral see a few frames
  uiCharging = Serial.isPlugged();
  loadBatteryCal();
  // Power came back with the RTC's time lost: the battery had run completely flat.
  learnBattery(vbat, uiCharging, wake == Wake::PowerOn && rtcPresent && !rtcOk, now);
  int battPct = batteryPercent(vbat);
  // On battery the charge can only go down: ignore small upward noise in the reading.
  if (battPct >= 0 && st.lastBatt >= 0 && !uiCharging && battPct > st.lastBatt && battPct - st.lastBatt < 10)
    battPct = st.lastBatt;
  st.lastBatt = battPct;
  uiBattPct = battPct;
  // Battery-life estimate: remember where the charge stood when we came off the cable.
  if (uiCharging || battPct < 0) st.battRefT = 0;
  else if (rtcOk && (st.battRefT == 0 || battPct > st.battRefPct)) st.battRefT = now, st.battRefPct = battPct;
  // Battery history: at most one point per 30 min, plus one whenever the cable
  // goes in or out. Only on wakes that happen anyway: no extra battery cost.
  if (hist.magic != HIST_MAGIC || hist.n > MAX_BATT_POINTS || hist.sum != histSum()) {
    memset(&hist, 0, sizeof hist);
    hist.magic = HIST_MAGIC;
  }
  if (rtcOk && battPct >= 0) {
    const BattPoint *last = hist.n ? &hist.p[hist.n - 1] : nullptr;
    if (!last || now - last->t >= 30 * 60 || last->usb != uiCharging || now < last->t) {
      if (hist.n == MAX_BATT_POINTS) {
        memmove(hist.p, hist.p + 1, sizeof hist.p[0] * (MAX_BATT_POINTS - 1));
        hist.n--;
      }
      hist.p[hist.n++] = {now, (int8_t)battPct, (uint8_t)uiCharging};
    }
  }
  hist.sum = histSum();
  // A restart, like the one after an update, forgets when the cable came off. The log
  // survives it. Go back while the charge only fell.
  if (rtcOk && battPct >= 0 && !uiCharging && st.battRefT == now) {
    for (int i = hist.n - 1; i >= 0; i--) {
      const BattPoint &p = hist.p[i];
      if (p.usb || p.t > st.battRefT || p.pct < st.battRefPct) break;
      st.battRefT = p.t, st.battRefPct = p.pct;
    }
  }
  LOG("\n#%lu wake=%d rtc=%s now=%lu vbat=%.2f (%d%%, scale %.2f-%.2f V)\n", st.boots, (int)wake,
      rtcOk ? "ok" : "invalid", now, vbat, battPct, calEmpty, calFull);

  if (battPct >= 0 && vbat < CRITICAL_BATT_V) {
    View c{Screen::Critical};
    c.battPct = battPct;
    const uint32_t h = viewHash(c);
    if (h != st.shownHash) render(c), st.shownHash = h;
    sleepUntil(now, 0, true);
  }

  bool tapSync = false;  // someone is waiting for this sync
  bool manualTap = false;
  bool joined = false;
  if (wake == Wake::Plic) {
    const uint32_t pressed = millis();
    while (digitalRead(PIN_PLIC) == LOW && millis() - pressed < 1000) delay(5);
    if (digitalRead(PIN_PLIC) == LOW) {
      usbMode(now, battPct, vbat);
      tapSync = true;
    } else {
      // The menu may change settings, networks and meeting choices.
      joined = openMenu(now, battPct, vbat, false);
    }
  } else if (wake == Wake::Ploc) {
    waitRelease();  // with a pause, before accepting a second press
    if (rtcOk) now = rtcNow();
    if (askToEndMeeting(now, battPct, vbat)) tapSync = false;
    else if (wifiDown()) tapSync = openMenu(now, battPct, vbat, false, true);
    else tapSync = manualTap = true;
  }

  if (st.lastSyncOk && rtcOk && now >= st.nextSyncAt && cfg.syncMin) {
    st.nextSyncAt = nextSyncWindow(now);
  }
  const bool syncDue = tapSync || joined || wake == Wake::PowerOn || !rtcOk ||
                       st.lastSyncOk == 0 || now >= st.nextSyncAt;
  bool markShown = false;  // the panel shows the sync indicator
  if (syncDue) {
    const View before = buildView(now, battPct, vbat);
    // A cached reminder shouldn't have to wait for Wi-Fi or an Apps Script cold start.
    const bool newReminder = before.reminders.latestAt > st.lastReminderAt;
    // Start listening as soon as the sync indicator begins to appear.
    menuPressed = false;
    attachInterrupt(digitalPinToInterrupt(PIN_PLIC), onPlic, FALLING);
    if (button || newReminder) {
      showStatus(before, vbat, manualTap ? StatusChange::Tap : StatusChange::SyncStart);
      markShown = true;
    }
    if (newReminder) {
      // A Plic press used to silence the reminder belongs to the tone.
      const bool requested = menuPressed && digitalRead(PIN_PLIC) != LOW;
      playAlerts(before);
      menuPressed = requested;
    }
    const bool offer = syncCalendar(now, manualTap);
    detachInterrupt(digitalPinToInterrupt(PIN_PLIC));
    // A slow or failed sync may have crossed another reminder or meeting boundary.
    const uint32_t afterSync = rtcNow();
    if (afterSync) now = afterSync;
    if (offer) {
      // Give an explicit menu press and imminent calendar alerts priority.
      if (menuPressed || !updateWindow(now)) wifiOff();
      else {
        const View status = buildView(now, battPct, vbat);
        offerInstall(updVersion, &status);
        markShown = false;
        const uint32_t afterPrompt = rtcNow();
        if (afterPrompt) now = afterPrompt;
      }
    }
  }
  if (syncDue && menuPressed && wake != Wake::Plic) {
    LOG("Plic pressed during sync: opening menu\n");
    if (openMenu(now, battPct, vbat, markShown)) st.nextSyncAt = now;
    markShown = false;
  }

  const View v = buildView(now, battPct, vbat);
  showStatus(v, vbat, markShown ? StatusChange::SyncEnd : StatusChange::Idle);
  playAlerts(v);

  // Next wake: earliest boundary of an alerting meeting, reminder or sync.
  uint32_t wakeAt = st.nextSyncAt;
  for (int i = 0; i < st.n; i++) {
    const Event &e = st.ev[i];
    if (!eventAlerts(e)) continue;
    if (e.s > now) wakeAt = min(wakeAt, e.s);
    if (e.e > now) wakeAt = min(wakeAt, e.e);
  }
  // Each weather change uses stored estimates, never a new radio wake.
  wakeAt = min(wakeAt, weather::nextChange(now));
  // Fall back to local hours if the user opted in but the estimate expired.
  const uint32_t today = toLocal(now) / 86400 * 86400 - st.tz * 60;
  auto nextLocal = [&](uint32_t minute) {
    uint32_t t = today + minute * 60;
    if (t <= now) t += 86400;
    wakeAt = min(wakeAt, t);
  };
  if (inactive.from != inactive.until) {
    nextLocal(inactive.from);
    nextLocal(inactive.until);
  }
  nextLocal(16 * 60);
  nextLocal(0);  // today's agenda and holiday change at local midnight
  if (cfg.weatherEnabled) {
    nextLocal(12 * 60);
    if (!v.conditions.known()) { nextLocal(5 * 60); nextLocal(18 * 60); }
  }
  if (v.next && !*dayLabel(v.next->s, now)) {
    if (v.next->s > now + AGENDA_AHEAD_S) wakeAt = min(wakeAt, v.next->s - AGENDA_AHEAD_S);
    if (v.next->s > now + 7200) wakeAt = min(wakeAt, v.next->s - 7200);
  }
  // Only a visible timeline needs periodic movement. Any earlier wake also
  // positions it at the current minute, without changing the radio schedule.
  if ((v.screen == Screen::Busy || v.screen == Screen::Free) && v.featured())
    wakeAt = min(wakeAt, now - now % AGENDA_TICK_S + AGENDA_TICK_S);
  wakeAt = min(wakeAt, now + 86400);  // at least daily (manual sync has no timed wake)
  if (wakeAt <= now) wakeAt = now + 15;
  // A countdown tick only refreshes the display. Radio and audio remain
  // scheduled independently. Allow for drawing or playing a longer tone.
  uint32_t next = v.reminders.nextAt;
  if (cfg.countdown) next = min(next, v.reminders.nextMinuteAt(now));
  wakeAt = min(next, wakeAt);
  if (wakeAt < now + 15) wakeAt = max(wakeAt, rtcNow() + 1);
  sleepUntil(now, wakeAt, false);
}

void loop() {}
