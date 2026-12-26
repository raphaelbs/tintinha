// Browser adapter for the same setup(), mock peripherals and panel used in
// test/simulate.sh. Only the peripheral boundaries cross into JavaScript.
#include "app.h"
#include "hardware.h"
#include "ota.h"
#include <ArduinoJson.h>
#include <emscripten.h>

void setup();
using sim::board;

EM_JS(int, currentTime, (), { return Module.hw.epoch; });
EM_JS(int, keys, (), { return Module.hw.keys; });
EM_ASYNC_JS(int, waitForIO, (int ms, int light), {
  return await Module.hw.wait(ms, !!light);
});
EM_JS(void, sendFrame, (int kind, const uint8_t *draw, const uint8_t *actual, const uint8_t *level), {
  const bits = HEAPU8.slice(draw, draw + 5000);
  const pulses = level ? HEAPU8.slice(level, level + 40000) : null;
  let mismatch = 0;
  if (kind & 15) for (let i = 0; i < 5000; ++i) {
    let b = bits[i] ^ HEAPU8[actual + i];
    while (b) { ++mismatch; b &= b - 1; }
  }
  Module.hw.frame(kind & 15, bits, pulses, mismatch, !!(kind & 16));
});
EM_JS(void, sendAudio, (const uint8_t *data, int n), {
  const mono = new Int16Array(n >> 2);
  for (let i = 0; i < mono.length; ++i) mono[i] = HEAP16[(data >> 1) + i * 2];
  postMessage({ type: 'audio', mono }, [mono.buffer]);
});
EM_JS(void, notify, (const char *json), { const s = JSON.parse(UTF8ToString(json)); if (s.type === "sleep") Module.hw.report(s); else postMessage(s); });

// Things a visitor cannot tell from the screen alone. The site explains them.
static bool seed = false, synced = false, connecting = false, phone = false, rejoined = false;

namespace sim::web {
void forgetKeys();  // keys.cpp
void postKeys(const char *json) { notify(json); }
static uint32_t pending = 0;
uint32_t now() { return currentTime(); }
bool pressed(int pin) {
  return keys() & (pin == PIN_BTN_PWR ? 1 : pin == PIN_BTN_BOOT ? 2 : 0);
}

void wait(uint32_t ms, bool light) {
  // Group one-millisecond BUSY samples. Yield to the worker frequently
  // enough for the real firmware to debounce taps during a display scan.
  if (phone != board.hotspot) {
    phone = board.hotspot;
    if (phone) notify(R"({"type":"phone"})");
  }
  pending += ms;
  board.ms += ms;
  if (pending < 6 && !light) return;
  const int result = waitForIO(pending, light);
  if (light) board.ms -= pending - uint32_t(result >> 1);
  if ((result & 1) && board.fallingEdge) board.fallingEdge();
  pending = 0;
}

void frame(int kind, const uint8_t *drawing, const uint8_t *level) {
  sendFrame(kind, drawing, board.panel.data(), level);
}
void audio(const uint8_t *data, size_t n) { sendAudio(data, n); }
}  // namespace sim::web

// These names, the city and the entire HTTP transport live in this worker.
// The menu still uses the firmware's network list, QR and confirmation paths.
static std::vector<WifiNet> nets{{"Quintal", ""}, {"Studio", ""}};
void loadNetworks() {}
int netCount() { return nets.size(); }
const WifiNet &netAt(int index) { return nets.at(index); }
void forgetNet(int index) {
  weather::forget(nets.at(index).ssid);
  nets.erase(nets.begin() + index);
  if (st.netIdx == index) st.wifiCached = false;
  if (st.netIdx > index) --st.netIdx;
  if (st.netIdx >= netCount()) st.netIdx = 0;
  weather::load();
}
void addNet(const char *ssid, const char *) {
  int i = 0;
  while (i < netCount() && strcmp(ssid, nets[i].ssid)) ++i;
  if (i < netCount() || i == MAX_NETS) nets.erase(nets.begin() + min(i, MAX_NETS - 1));
  nets.emplace(nets.begin());  // like the firmware, newest first
  strlcpy(nets[0].ssid, ssid, sizeof nets[0].ssid);
  st.wifiCached = false;
}
bool hasCalendar() { return true; }
// The fictional phone brings a network that works, even with Wi-Fi switched off.
bool joinNet(int index, uint32_t, int32_t, const uint8_t *) {
  delay(1450);
  rejoined |= !board.online;
  st.wifiCached = board.wifiActive = board.online = true;
  st.netIdx = index;
  return true;
}
const char *calendarUrl() {
  synced = !seed;  // weather and update checks never ask for it
  return "https://example.invalid/?demo=1";
}
void setCalendarUrl(const char *) {}
bool connectWifi() {
  if (!seed) {
    connecting = true;
    notify(R"({"type":"connecting"})");
    delay(1450);
  }
  ++board.connections;
  board.wifiActive = seed || (board.online && netCount());
  st.wifiCached = board.wifiActive && netCount();
  if (!board.wifiActive) setErr("%s", tr(netCount() ? S_E_NONE_NEAR : S_E_NO_WIFI));
  return board.wifiActive;
}
void wifiOff() {
  board.wifiActive = false;
  if (connecting) notify(R"({"type":"disconnected"})");
  connecting = false;
}

static uint32_t nextAlarm() {
  if (!(board.wakeSources & (1ULL << PIN_RTC_INT))) return 0;
  const auto bcd = [](int i) { return 10 * (Wire.data[i] >> 4) + (Wire.data[i] & 15); };
  const uint32_t now = board.now();
  // The PCF85063 alarm has a one-second guard, and the firmware always
  // wakes at least daily. Recover the actual boundary for a paused clock.
  uint32_t at = now - now % 86400 + bcd(13) * 3600 + bcd(12) * 60 + bcd(11);
  // A fast-forward can cross an alarm during a long chime. Use the day
  // register so that a missed alarm wakes immediately, not a day later.
  const time_t today = now, tomorrow = now + 86400;
  if (bcd(14) == gmtime(&tomorrow)->tm_mday) at += 86400;
  else if (bcd(14) != gmtime(&today)->tm_mday) return now;
  return at - 1;
}

static bool savedKey(const std::string &key) {
  return key == "cfg" || key == "choices" || key == "inactive" || key == "ended" ||
         (key.size() == 11 && !key.compare(0, 3, "wx1"));
}

static void report(bool installed) {
  JsonDocument d;
  d["type"] = "sleep";
  d["version"] = fwVersion();
  d["next"] = nextAlarm();
  d["installed"] = installed;
  d["connections"] = board.connections;
  d["synced"] = synced;
  d["rejoined"] = rejoined;
  d["history"] = hist.n;
  d["error"] = st.lastErr;
  d["weather"] = bool(cfg.weatherEnabled);
  d["motion"] = cfg.motion == Motion::On;
  d["from"] = inactive.from;
  d["until"] = inactive.until;
  d["language"] = cfg.lang;
  d["reminders"] = cfg.reminders.count;
  d["battery"] = uiBattPct;
  d["events"] = st.n;
  for (const auto &entry : board.flash) {
    if (!savedKey(entry.first)) continue;
    auto bytes = d["storage"][entry.first].to<JsonArray>();
    for (auto byte : entry.second) bytes.add(byte);
  }
  auto names = d["storage"]["nets"].to<JsonArray>();
  for (const auto &net : nets) names.add(net.ssid);
  std::string data;
  serializeJson(d, data);
  notify(data.c_str());
}

static void restore(JsonVariantConst storage, unsigned language) {
  cfg = {};
  // A new badge speaks the language of the page. The setting on the badge wins later.
  if (language < LANG_COUNT) cfg.lang = language;
  cfg.weatherEnabled = 1;
  cfg.reminders.count = 2;
  cfg.autoUpdate = false;
  cfg.motion = Motion::On;
  saveSettings();
  for (auto entry : storage.as<JsonObjectConst>()) {
    const std::string key = entry.key().c_str();
    if (!savedKey(key)) continue;
    auto bytes = entry.value().as<JsonArrayConst>();
    if (!bytes || bytes.size() > 768) continue;
    if (key == "cfg" && (bytes.size() != sizeof cfg ||
        bytes[offsetof(Settings, lang)].as<unsigned>() >= LANG_COUNT)) continue;
    auto &dst = board.flash[key];
    dst.clear();
    for (auto byte : bytes) dst.push_back(byte.as<uint8_t>());
  }
  auto list = storage["nets"].as<JsonArrayConst>();
  if (list) {
    nets.clear();
    for (int i = list.size(); i--;) if (list[i].is<const char *>()) addNet(list[i].as<const char *>(), "");
  }
  board.timezone = 0;  // the virtual clock already supplies local civil time
  board.ipLocation = R"({"success":true,"city":"Recife","region":"Pernambuco","country_code":"BR","latitude":-8.05,"longitude":-34.88})";
  board.cityQuery = "Lisbon";
  board.cityResults = R"({"results":[{"name":"Lisbon","admin1":"Lisbon","country_code":"PT","latitude":38.72,"longitude":-9.14}]})";
}

static void forecast(JsonVariantConst scene) {
  JsonDocument data;
  auto h = data["hourly"].to<JsonObject>();
  const auto first = board.now() / 3600 * 3600;
  const int sky = scene["sky"] | 0;
  for (uint32_t i = 0; i < 24; ++i) {
    const uint32_t t = first + i * 3600;
    const int hour = t / 3600 % 24;
    h["time"].add(t);
    h["temperature_2m"].add(scene["temperature"] | 24);
    h["weather_code"].add(sky < 0 ? 1 : sky);
    h["is_day"].add(int(hour >= 6 && hour < 18));
    h["wind_speed_10m"].add(sky == -1 ? 36 : 4);
  }
  board.forecast.clear();
  serializeJson(data, static_cast<std::string &>(board.forecast));
}

static int adcFor(int pct, bool charging) {
  // Zero sits below the real low-voltage cutoff. The charger lifts the cell
  // above it again, otherwise plugging in could never leave "Charge me".
  if (pct <= 0) return charging ? 1675 : 1630;
  int lo = 1700, hi = 2075;
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    if (batteryPercent(mid * 2 / 1000.0f) < pct) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

// A new visitor would only ever see "Collecting data". Give the badge two
// fictional days that end at the charge in the scenario: about 1.2% an hour
// while awake, less overnight, and 15% an hour on the cable. setup() has just
// validated the log and added the current point, so extend that one backward.
static void seedBattery() {
  if (hist.magic == 0 || uiBattPct < 0) return;
  constexpr int HOURS = 48;
  static_assert(HOURS < MAX_BATT_POINTS);
  const uint32_t now = board.now();
  float level = uiBattPct;
  bool cable = uiCharging, current = !cable;  // current = the discharge still running
  hist.p[HOURS] = {now, int8_t(uiBattPct), uint8_t(cable)};
  for (int i = HOURS - 1; i >= 0; --i) {
    const uint32_t t = now - (HOURS - i) * 3600;
    const int hour = t / 3600 % 24;
    if (cable) level = max(level - 15, min(level, 20.0f));
    else level = min(level + (hour >= 7 && hour < 23 ? 1.2f : 0.25f), 100.0f);
    hist.p[i] = {t, int8_t(lroundf(level)), uint8_t(cable)};
    if (current) {
      st.battRefT = t;
      st.battRefPct = hist.p[i].pct;
    }
    if (cable ? level <= 20 : level >= 100) {
      cable = !cable;
      current = false;
    }
  }
  hist.n = HOURS + 1;
  // Same checksum as histSum() in main.cpp. The next wake discards the log if
  // they ever differ, which web/test.cjs would notice.
  hist.sum = hist.magic ^ hist.n;
  const auto *bytes = reinterpret_cast<const uint8_t *>(hist.p);
  for (size_t i = 0; i < sizeof hist.p; ++i) hist.sum = hist.sum * 31 + bytes[i];
}

// Each entry is one wake. A scenario load seeds a cached calendar even
// when the next manual sync is configured to fail. BOOT always goes through
// the normal connection, parser, update check, and prompt in setup().
extern "C" EMSCRIPTEN_KEEPALIVE void wakeBadge(const char *json, int pin) {
  JsonDocument args;
  if (deserializeJson(args, json)) return;
  const auto scene = args.as<JsonVariantConst>();
  if (!st.boots) restore(scene["storage"], scene["language"] | 0u);
  seed = pin < 0;
  if (seed) {
    st = {};
    sim::web::forgetKeys();
    if (scene["weather"].is<bool>())
      board.flash["cfg"][offsetof(Settings, weatherEnabled)] = scene["weather"].as<bool>();
    if (scene["birdsong"] | false) {
      board.flash["cfg"][offsetof(Settings, reminderTone)] = static_cast<uint8_t>(Ringtone::Chirp);
      board.flash["cfg"][offsetof(Settings, meetingTone)] = static_cast<uint8_t>(savedStart(Ringtone::Serenade));
    }
    board.events.clear();
    serializeJson(scene["events"], static_cast<std::string &>(board.events));
    memcpy(&cfg, board.flash["cfg"].data(), sizeof cfg);
    st.wifiCached = netCount() > 0;
    weather::load();
  }
  forecast(scene);
  if (seed && cfg.weatherEnabled) weather::refresh(board.now(), weather::Request::Refresh);
  board.ms = board.timer = 0;
  sim::web::pending = 0;
  synced = connecting = phone = rejoined = board.hotspot = false;
  board.wakeSources = 0;
  board.wake = pin < 0 ? 0 : 1ULL << pin;
  board.frames.clear();
  board.holds.clear();
  board.scans.clear();
  board.tones.clear();
  board.toneTimes.clear();
  board.weatherRequests.clear();
  board.fullRefreshes = 0;
  board.netDrive.fill(0);
  board.usb = scene["charging"] | false;
  board.adc = adcFor(scene["battery"] | 75, board.usb);
  // Measured on a badge. The browser tests ask for a faster panel.
  const bool fast = scene["fast"] | false;
  board.scanMs = fast ? 26 : 57;
  board.partialMs = fast ? 92 : 379;
  board.fullRefreshMs = seed ? 0 : fast ? 460 : 2065;
  board.online = scene["wifi"] | true;
  board.nearby = {"Guest garden"};
  if (board.online) for (const auto &net : nets) if (net.ssid != board.nearby[0]) board.nearby.push_back(net.ssid);
  board.phoneJoins = 3500;
  board.phoneOpens = 1500;
  board.replies = {{{"s", "Guest garden"}}};
  board.calendarCode = seed || !(scene["fail"] | false) ? 200 : 503;
  sim::ota = {};
  const String base = "https://github.com/raphaelbs/tintinha/releases/";
  const bool update = !seed && (scene["update"] | false);
  sim::ota.replies[base + "latest"] = {302, base + "tag/v" + (update ? "9.9.9" : fwVersion())};
  // The fictional release brings the newest entry of the real news files.
  static const char *const news[] = {
#include "news.inc"
  };
  static const char *const codes[] = {"en", "pt", "es", "fr", "de", "zh"};
  for (int i = 0; i < LANG_COUNT; ++i) sim::ota.news[String("news-") + codes[i] + ".txt"] = news[i];
  sim::ota.delayMs = seed ? 0 : 260;
  sim::ota.complete = !(scene["cutDownload"] | false);  // only web/test.cjs cuts it short
  board.connections = 0;
  uiKnown = false;  // RAM does not survive deep sleep
  try {
    setup();
  } catch (const sim::Sleep &) {
    if (seed) seedBattery();
    report(false);
  } catch (const sim::Restart &) {
    // A simulated installation never fetches a binary or replaces this module.
    epdOff();
    board.fallingEdge = nullptr;
    board.interruptPin = -1;
    board.flash.erase("pending");
    wifiOff();
    report(true);
  }
}
