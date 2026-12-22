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
  if (kind) for (let i = 0; i < 5000; ++i) {
    let b = bits[i] ^ HEAPU8[actual + i];
    while (b) { ++mismatch; b &= b - 1; }
  }
  Module.hw.frame(kind, bits, pulses, mismatch);
});
EM_JS(void, sendAudio, (const uint8_t *data, int n), {
  const mono = new Int16Array(n >> 2);
  for (let i = 0; i < mono.length; ++i) mono[i] = HEAP16[(data >> 1) + i * 2];
  postMessage({ type: 'audio', mono }, [mono.buffer]);
});
EM_JS(void, notify, (const char *json), { const s = JSON.parse(UTF8ToString(json)); if (s.type === "sleep") Module.hw.report(s); else postMessage(s); });

namespace sim::web {
static uint32_t pending = 0;
uint32_t now() { return currentTime(); }
bool pressed(int pin) {
  return keys() & (pin == PIN_BTN_PWR ? 1 : pin == PIN_BTN_BOOT ? 2 : 0);
}

void wait(uint32_t ms, bool light) {
  // Group one-millisecond BUSY samples. Yield to the worker frequently
  // enough for the real firmware to debounce taps during a display scan.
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
static bool seed = false;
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
  for (const auto &net : nets) if (!strcmp(ssid, net.ssid)) return;
  if (netCount() == MAX_NETS) return;
  nets.emplace_back();
  strlcpy(nets.back().ssid, ssid, sizeof nets.back().ssid);
}
const char *calendarUrl() { return "https://example.invalid/?demo=1"; }
void setCalendarUrl(const char *) {}
bool connectWifi() {
  if (!seed) {
    notify(R"({"type":"connecting"})");
    delay(1450);
  }
  ++board.connections;
  board.wifiActive = seed || (board.online && netCount());
  st.wifiCached = board.wifiActive && netCount();
  if (!board.wifiActive) setErr("%s", tr(netCount() ? S_E_NONE_NEAR : S_E_NO_WIFI));
  return board.wifiActive;
}
void wifiOff() { board.wifiActive = false; }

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

static void restore(JsonVariantConst storage) {
  cfg = {};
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
    for (auto s : list) if (s.is<const char *>()) addNet(s.as<const char *>(), "");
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

static int adcFor(int pct) {
  if (pct <= 0) return 1630;  // below the real low-voltage cutoff
  int lo = 1700, hi = 2075;
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    if (batteryPercent(mid * 2 / 1000.0f) < pct) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

// Each entry is one wake. A scenario load seeds a cached calendar even
// when the next manual sync is configured to fail. BOOT always goes through
// the normal connection, parser, update check, and prompt in setup().
extern "C" EMSCRIPTEN_KEEPALIVE void wakeBadge(const char *json, int pin) {
  JsonDocument args;
  if (deserializeJson(args, json)) return;
  const auto scene = args.as<JsonVariantConst>();
  if (!st.boots) restore(scene["storage"]);
  seed = pin < 0;
  if (seed) {
    st = {};
    if (scene["weather"].is<bool>())
      board.flash["cfg"][offsetof(Settings, weatherEnabled)] = scene["weather"].as<bool>();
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
  board.adc = adcFor(scene["battery"] | 75);
  board.fullRefreshMs = seed ? 0 : 460;
  board.online = scene["wifi"] | true;
  board.calendarCode = seed || !(scene["fail"] | false) ? 200 : 503;
  sim::ota = {};
  const String base = "https://github.com/raphaelbs/tintinha/releases/";
  const bool update = !seed && (scene["update"] | false);
  sim::ota.replies[base + "latest"] = {302, base + "tag/v" + (update ? "9.9.9" : fwVersion())};
  sim::ota.delayMs = seed ? 0 : 260;
  board.connections = 0;
  try {
    setup();
  } catch (const sim::Sleep &) {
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
