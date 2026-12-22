// Counts what goes wrong and, with consent, sends the totals to PostHog once a day.
//
// Reports can't be linked to each other: every one has a new random ID that is never
// stored. The time is cut to the day and the location lookup is switched off.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_http_client.h>
#include <esp_random.h>
#include <esp_system.h>
#include <ctime>
#include "esp_crt_bundle.h"
#include "app.h"

// Set by the official release workflow (tools/version.py). The key can only
// write, so it is safe in a public binary. Without it nothing is ever sent.
#ifndef TELEMETRY_KEY
#define TELEMETRY_KEY ""
#endif

namespace telemetry {
constexpr const char *URL = "https://us.i.posthog.com/i/v1/analytics/events";
constexpr uint32_t RETRY_S = 4 * 3600;
constexpr int STATS = (int)Stat::Count;
static const char *const NAMES[] = {
  "panic", "watchdog", "brownout",
  "sync_ok", "sync_wifi", "sync_dns", "sync_tls", "sync_http", "sync_relay", "sync_data",
  "update_failed", "update_rolled_back"
};
static_assert(sizeof NAMES / sizeof *NAMES == STATS);

// Survives deep sleep, crashes and updates, like the battery history. A power
// loss leaves garbage, which the checksum catches.
struct Log {
  uint32_t magic;
  uint32_t triedAt;
  uint16_t count[STATS];
  uint32_t sum;
};
RTC_NOINIT_ATTR static Log tally;
constexpr uint32_t LOG_MAGIC = 0x7E1E0001 ^ sizeof(Log);

enum class Consent : uint8_t { No, Yes, Unasked };
static Consent consent = Consent::Unasked;
static uint32_t sentDay = 0;  // UTC day of the last report

static uint32_t checksum() {
  uint32_t s = tally.magic ^ tally.triedAt;
  for (auto n : tally.count) s = s * 31 + n;
  return s;
}

static void clear() {
  memset(tally.count, 0, sizeof tally.count);
  tally.sum = checksum();
}

void begin() {
  if (tally.magic != LOG_MAGIC || tally.sum != checksum()) {
    tally.magic = LOG_MAGIC;
    tally.triedAt = 0;
    clear();
  }
  consent = Consent::Unasked;
  sentDay = 0;
  Preferences p;
  if (p.begin("badge", true)) {
    uint8_t saved = 0;
    if (p.isKey("share") && p.getBytes("share", &saved, 1) == 1) consent = saved == 1 ? Consent::Yes : Consent::No;
    if (p.isKey("shareDay")) p.getBytes("shareDay", &sentDay, sizeof sentDay);
    p.end();
  }
  switch (esp_reset_reason()) {
    case ESP_RST_PANIC: note(Stat::Panic); break;
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: note(Stat::Watchdog); break;
    case ESP_RST_BROWNOUT: note(Stat::Brownout); break;
    default: break;
  }
}

void note(Stat s) {
  uint16_t &n = tally.count[(int)s];
  if (n < UINT16_MAX) ++n;
  tally.sum = checksum();
}

unsigned count(Stat s) { return tally.count[(int)s]; }

const char *batteryUse() {
  const float perDay = batteryDrain(uiBattPct);
  return perDay <= 0 ? "" : perDay < 2 ? "0-2%" : perDay < 5 ? "2-5%" : perDay < 10 ? "5-10%" : perDay < 20 ? "10-20%" : "20%+";
}

bool available() { return TELEMETRY_KEY[0]; }
bool enabled() { return available() && consent == Consent::Yes; }
bool shouldAsk() { return available() && consent == Consent::Unasked && st.lastSyncOk; }

void setEnabled(bool on) {
  consent = on ? Consent::Yes : Consent::No;
  const uint8_t saved = on;
  Preferences p;
  if (!p.begin("badge", false)) return;
  p.putBytes("share", &saved, 1);
  p.end();
}

// One per UTC day, so the number of reports in a day is the number of badges.
bool due(uint32_t now) {
  return enabled() && now / 86400 != sentDay && (!tally.triedAt || now < tally.triedAt || now - tally.triedAt >= RETRY_S);
}

static void randomId(char (&out)[37]) {
  uint8_t b[16];
  esp_fill_random(b, sizeof b);
  b[6] = (b[6] & 0x0f) | 0x40;  // UUID version 4
  b[8] = (b[8] & 0x3f) | 0x80;
  char *p = out;
  for (int i = 0; i < 16; ++i) {
    if (i == 4 || i == 6 || i == 8 || i == 10) *p++ = '-';
    p += snprintf(p, 3, "%02x", b[i]);
  }
}

static void isoTime(char (&out)[25], uint32_t utc) {
  const time_t t = utc;
  strftime(out, sizeof out, "%Y-%m-%dT%H:%M:%S.000Z", gmtime(&t));
}

void send(uint32_t now) {
  tally.triedAt = now;
  tally.sum = checksum();

  char sentAt[25], day[25], id[37], request[37];
  isoTime(sentAt, now);
  isoTime(day, now - now % 86400);
  JsonDocument doc;
  doc["created_at"] = sentAt;
  auto event = doc["batch"].add<JsonObject>();
  event["event"] = "badge_report";
  event["timestamp"] = day;
  randomId(id);
  event["uuid"] = id;
  randomId(id);
  event["distinct_id"] = id;
  event["options"]["process_person_profile"] = false;
  auto fields = event["properties"].to<JsonObject>();
  fields["$geoip_disable"] = true;
  fields["version"] = fwVersion();
  for (int i = 0; i < STATS; ++i) fields[NAMES[i]] = tally.count[i];
  if (*batteryUse()) fields["battery_per_day"] = batteryUse();
  std::string body;
  serializeJson(doc, body);

  esp_http_client_config_t config{};
  config.url = URL;
  config.method = HTTP_METHOD_POST;
  config.timeout_ms = 4000;
  config.buffer_size_tx = 1024;
  config.disable_auto_redirect = true;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  const auto client = esp_http_client_init(&config);
  if (!client) return;
  char agent[40];
  snprintf(agent, sizeof agent, "Tintinha/%s", fwVersion());
  randomId(request);
  esp_http_client_set_header(client, "Authorization", "Bearer " TELEMETRY_KEY);
  esp_http_client_set_header(client, "Content-Type", "application/json");
  esp_http_client_set_header(client, "User-Agent", agent);
  esp_http_client_set_header(client, "PostHog-Sdk-Info", agent);
  esp_http_client_set_header(client, "PostHog-Request-Id", request);
  esp_http_client_set_header(client, "PostHog-Attempt", "1");
  esp_http_client_set_header(client, "PostHog-Request-Timestamp", sentAt);
  esp_http_client_set_post_field(client, body.data(), body.size());
  const bool ok = esp_http_client_perform(client) == ESP_OK && esp_http_client_get_status_code(client) == 200;
  esp_http_client_cleanup(client);
  LOG("report %s\n", ok ? "sent" : "not sent");
  if (!ok) return;  // keep counting, try again in a few hours

  tally.triedAt = 0;  // the wait is only for failures
  clear();
  sentDay = now / 86400;
  Preferences p;
  if (!p.begin("badge", false)) return;
  p.putBytes("shareDay", &sentDay, sizeof sentDay);
  p.end();
}
}  // namespace telemetry
