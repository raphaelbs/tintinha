// Weather is optional. A city and 24 hourly estimates belong to one saved
// network. Changing networks never carries a previous city's temperature over.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <cmath>
#include <Preferences.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <memory>
#include "app.h"

namespace weather {

constexpr int HOURS = 24;
constexpr uint32_t REFRESH_S = 3 * 3600;
struct Forecast {
  uint32_t first = 0, fetched = 0;
  Conditions hours[HOURS]{};
};
struct LocalWeather {
  char ssid[33]{};
  City city{};
  Forecast forecast{};
};
static LocalWeather local;

// NVS keys are short. Check the original name too, even if two keys collide.
// Neither the SSID nor the key leaves the device.
static void keyFor(const char *ssid, char (&key)[16]) {
  uint32_t id = 2166136261u;
  while (*ssid) id = (id ^ (uint8_t)*ssid++) * 16777619u;
  snprintf(key, sizeof key, "wx1%08lx", (unsigned long)id);
}

static const char *network() {
  return st.netIdx < netCount() ? netAt(st.netIdx).ssid : "";
}

static bool valid(const City &c) {
  return c.name[0] && !c.name[sizeof c.name - 1] && !c.region[sizeof c.region - 1] && !c.country[2] &&
         abs(c.latitude) <= 9000 && abs(c.longitude) <= 18000;
}

void load() {
  local = {};
  if (!cfg.weatherEnabled || !*network()) return;
  char key[16];
  keyFor(network(), key);
  Preferences p;
  if (!p.begin("badge", true)) return;
  const bool ok = p.getBytesLength(key) == sizeof local && p.getBytes(key, &local, sizeof local) == sizeof local;
  p.end();
  if (!ok || local.ssid[32] || strcmp(local.ssid, network()) || !valid(local.city)) {
    local = {};
    strlcpy(local.ssid, network(), sizeof local.ssid);
  }
}

void forget(const char *ssid) {
  if (!*ssid) return;
  char key[16];
  keyFor(ssid, key);
  Preferences p;
  if (p.begin("badge", false)) {
    if (p.isKey(key)) p.remove(key);
    p.end();
  }
  if (!strcmp(local.ssid, ssid)) local = {};
}

static void save() {
  char key[16];
  keyFor(local.ssid, key);
  Preferences p;
  if (!p.begin("badge", false)) return;
  p.putBytes(key, &local, sizeof local);
  p.end();
}

static void checkNetwork() {
  if (cfg.weatherEnabled && strcmp(local.ssid, network())) load();
}

const City &city() { checkNetwork(); return local.city; }

Conditions at(uint32_t now) {
  checkNetwork();
  const Forecast &f = local.forecast;
  if (!cfg.weatherEnabled || !f.first || now < f.first) return {};
  const uint32_t slot = (now - f.first) / 3600;
  if (slot >= HOURS) return {};
  const auto &c = f.hours[slot];
  return c.known() && c.daylight <= 1 && c.celsius >= -90 && c.celsius <= 65 ? c : Conditions{};
}

Period period(unsigned localHour, Conditions c) {
  // Use sunrise/sunset at the selected city when available. Keep the
  // calendar's local time for noon and for the offline fallback.
  const bool day = c.known() ? c.daylight : (localHour >= 5 && localHour < 18);
  if (!day) return Period::Night;
  return localHour < 12 ? Period::Morning : Period::Afternoon;
}

uint32_t nextChange(uint32_t now) {
  const auto current = at(now);
  if (!current.known()) return UINT32_MAX;
  // No hourly wake when the next estimate would draw the same scene.
  for (uint32_t t = now - now % 3600 + 3600; t > now; t += 3600) {
    const auto next = at(t);
    if (next.sky != current.sky || next.daylight != current.daylight || next.celsius != current.celsius) return t;
  }
  return UINT32_MAX;
}

// HTTPS uses the same ESP certificate bundle as OTA. Accept a small JSON
// response only, with no redirects or calendar credentials.
constexpr size_t MAX_BODY = 8192;
struct Body {
  std::unique_ptr<char[]> data{new (std::nothrow) char[MAX_BODY]};
  size_t used = 0;
  bool oversized = false;
};

static esp_err_t receive(esp_http_client_event_t *e) {
  if (e->event_id != HTTP_EVENT_ON_DATA || e->data_len <= 0) return ESP_OK;
  Body &b = *static_cast<Body *>(e->user_data);
  if ((size_t)e->data_len > MAX_BODY - b.used) {
    b.oversized = true;
    return ESP_FAIL;
  }
  memcpy(b.data.get() + b.used, e->data, e->data_len);
  b.used += e->data_len;
  return ESP_OK;
}

static bool getJson(const char *url, JsonDocument &doc) {
  Body body;
  if (!body.data) return false;
  esp_http_client_config_t config{};
  config.url = url;
  config.method = HTTP_METHOD_GET;
  config.timeout_ms = 4500;
  config.disable_auto_redirect = true;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.event_handler = receive;
  config.user_data = &body;
  const auto client = esp_http_client_init(&config);
  if (!client) return false;
  const bool ok = esp_http_client_perform(client) == ESP_OK && esp_http_client_get_status_code(client) == 200 &&
                  !body.oversized && body.used;
  esp_http_client_cleanup(client);
  const char *json = body.data.get();
  return ok && !deserializeJson(doc, json, body.used);
}

static bool parseCity(JsonVariantConst src, City &out) {
  if (!src["latitude"].is<double>() || !src["longitude"].is<double>()) return false;
  const double lat = src["latitude"], lon = src["longitude"];
  if (!std::isfinite(lat) || !std::isfinite(lon) || fabs(lat) > 90 || fabs(lon) > 180) return false;
  const char *name = src["city"] | (src["name"] | "");
  const char *region = src["region"] | (src["admin1"] | "");
  strlcpy(out.name, name, sizeof out.name);
  strlcpy(out.region, region, sizeof out.region);
  const char *code = src["country_code"] | "";
  if (strlen(code) == 2) memcpy(out.country, code, 3);
  else out.country[0] = 0;
  utf8Trim(out.name);
  utf8Trim(out.region);
  out.latitude = (int16_t)lround(lat * 100);
  out.longitude = (int16_t)lround(lon * 100);
  return valid(out);
}

static bool locate(City &out) {
  JsonDocument doc;
  return getJson("https://ipwho.is/?fields=success,city,region,country_code,latitude,longitude", doc) &&
         doc["success"].as<bool>() && parseCity(doc.as<JsonVariantConst>(), out);
}

int search(const char *query, City *matches) {
  static const char *const languages[] = {"en", "pt", "es", "fr", "de", "zh"};
  static_assert(sizeof languages / sizeof languages[0] == LANG_COUNT);
  if (!cfg.weatherEnabled || !st.wifiCached || !matches) return -1;
  if (!query || strlen(query) < 2 || strlen(query) > 80) return 0;
  String url = "https://geocoding-api.open-meteo.com/v1/search?name=";
  for (const uint8_t *p = (const uint8_t *)query; *p; ++p) {
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9')) url += (char)*p;
    else {
      char escape[4];
      snprintf(escape, sizeof escape, "%%%02X", *p);
      url += escape;
    }
  }
  url += "&count=5&format=json&language=";
  url += languages[cfg.lang < LANG_COUNT ? cfg.lang : 0];
  JsonDocument doc;
  if (!getJson(url.c_str(), doc) || doc["error"].as<bool>()) return -1;
  int count = 0;
  for (JsonVariantConst result : doc["results"].as<JsonArrayConst>()) {
    if (count == MAX_CITIES) break;
    if (parseCity(result, matches[count])) ++count;
  }
  return count;
}

// Open-Meteo WMO interpretation codes, plus wind for otherwise dry skies.
static Sky sky(int code, float wind) {
  switch (code) {
    case 0: case 1: case 2: case 3:
      if (wind >= 32) return Sky::Wind;
      return code < 2 ? Sky::Clear : code == 2 ? Sky::PartlyCloudy : Sky::Cloudy;
    case 45: case 48: return Sky::Fog;
    case 51: case 53: case 55: case 56: case 57: return Sky::Drizzle;
    case 61: case 63: case 65: case 66: case 67: case 80: case 81: case 82: return Sky::Rain;
    case 71: case 73: case 75: case 77: case 85: case 86: return Sky::Snow;
    case 95: case 96: case 97: case 99: return Sky::Storm;
    default: return Sky::Unknown;
  }
}

static bool download(const City &place, uint32_t now, Forecast &result) {
  char url[220];
  snprintf(url, sizeof url, "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
           "&hourly=temperature_2m,weather_code,is_day,wind_speed_10m&forecast_hours=24&timeformat=unixtime",
           place.latitude / 100.0, place.longitude / 100.0);
  JsonDocument doc;
  if (!getJson(url, doc)) return false;
  const auto h = doc["hourly"].as<JsonObjectConst>();
  const uint32_t first = h["time"][0] | 0u;
  if (!first || first % 3600 || first > now || now - first >= 3600) return false;
  result.first = first;
  result.fetched = now;
  for (int i = 0; i < HOURS; ++i) {
    if ((h["time"][i] | 0u) != first + i * 3600u || !h["temperature_2m"][i].is<float>() ||
        !h["weather_code"][i].is<int>() || !h["is_day"][i].is<int>()) return false;
    const float temp = h["temperature_2m"][i];
    const int daylight = h["is_day"][i];
    const Sky kind = sky(h["weather_code"][i], h["wind_speed_10m"][i] | 0.0f);
    if (!std::isfinite(temp) || temp < -90 || temp > 65 || daylight < 0 || daylight > 1 || kind == Sky::Unknown)
      return false;
    result.hours[i] = {kind, (int8_t)lroundf(temp), (uint8_t)daylight};
  }
  return true;
}

bool refresh(uint32_t now, Request request, const City *choice) {
  if (!cfg.weatherEnabled || !now || !st.wifiCached || !*network()) return false;
  checkNetwork();
  if (request == Request::Scheduled && !choice && at(now).known() &&
      now >= local.forecast.fetched && now - local.forecast.fetched < REFRESH_S) return true;

  City place = choice ? *choice : local.city;
  if (!choice && (request == Request::Locate || !valid(place)) && !locate(place)) return false;
  if (!valid(place)) return false;
  const bool changed = !valid(local.city) || place.latitude != local.city.latitude ||
                       place.longitude != local.city.longitude || strcmp(place.name, local.city.name);
  Forecast fresh;
  const bool ok = download(place, now, fresh);
  if (ok || changed) {
    strlcpy(local.ssid, network(), sizeof local.ssid);
    local.city = place;
    // Keep an unexpired estimate on outages, but never for a different city.
    local.forecast = ok ? fresh : Forecast{};
    save();
  }
  return ok;
}

}  // namespace weather
