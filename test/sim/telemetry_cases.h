// Included by scenarios.cpp. Reports stop at the fake transport in ota.h.
#pragma once
#include <ArduinoJson.h>
namespace telemetryTest {
using sim::ota;
using telemetry::Stat;

static void prepare(int answer) {
  init("[" + meeting(4 * 3600) + "]");
  cfg.syncMin = 30;
  cfg.autoUpdate = false;
  saveSettings();
  if (answer < 0) board.flash.erase("share");
  else board.flash["share"] = {uint8_t(answer)};
}

static void sync(uint32_t at) {
  st.nextSyncAt = at;
  wake(at);
}

static void consent() {
  for (int answer : {-1, 0}) {
    prepare(answer);
    sync(start - 1100);
    assert(board.connections == 2 && ota.reports.empty());
  }
  // Nothing but a press is a yes. Afterwards the question never comes back.
  struct { std::vector<Press> presses; int saved; } cases[] = {
    {{{plic,0}, {ploc,200}, {ploc,1900,700}}, 1},
    {{{plic,0}, {plic,200}, {ploc,900}, {ploc,2500,700}}, 0},
    {{{plic,0}, {ploc,200,700}, {ploc,2500,700}}, 0},
    {{{plic,0}}, 0},
  };
  for (const auto &c : cases) {
    prepare(-1);
    wake(start - 1100, plic, c.presses);
    assert(board.flash.at("share") == std::vector<uint8_t>{uint8_t(c.saved)});
    const auto asked = board.frames.front();
    if (c.saved) capture("share-ask", asked);
    wake(start - 900, plic, {{plic,0}, {ploc,200,700}});
    assert(board.frames.front() != asked);
  }
  // Not before the calendar has worked once.
  prepare(-1);
  st.lastSyncOk = 0;
  st.nextSyncAt = start;
  wake(start - 1100, plic, {{plic,0}, {ploc,200,700}});
  assert(!board.flash.count("share"));
  puts("PASS  reports need a press on Yes, asked once, never before the first calendar sync");
}

static void daily() {
  prepare(1);
  sync(start - 1100);
  assert(ota.reports.size() == 1 && board.connections == 2);
  assert(ota.headers.at("Authorization") == "Bearer phc_simulated");
  sync(start + 1000);
  assert(ota.reports.size() == 1);
  board.online = false;
  sync(start + 2000);
  board.online = true;
  board.calendarCode = 503;
  sync(start + 4000);
  board.calendarCode = 200;
  const uint32_t tomorrow = start + 86400 - 1100;
  ota.reportCode = 500;
  sync(tomorrow);
  assert(ota.reports.size() == 2 && !st.fails && !st.lastErr[0]);
  sync(tomorrow + 1800);  // no retry on every sync
  assert(ota.reports.size() == 2);
  ota.reportCode = 200;
  board.resetReason = ESP_RST_PANIC;
  sync(tomorrow + 5 * 3600);
  board.resetReason = 0;
  assert(ota.reports.size() == 3);

  JsonDocument first, last;
  assert(!deserializeJson(first, ota.reports[0]) && !deserializeJson(last, ota.reports[2]));
  const JsonVariantConst event = last["batch"][0], fields = event["properties"];
  assert(fields["panic"] == 1 && fields["sync_wifi"] == 1 && fields["sync_http"] == 1);
  assert(fields["sync_ok"] == 4 && fields["version"] == fwVersion() && fields["$geoip_disable"] == true);
  assert(event["options"]["process_person_profile"] == false);
  assert(String(event["timestamp"] | "").find("T00:00:00.000Z") != std::string::npos);
  // No two reports share an ID.
  assert(event["distinct_id"] != first["batch"][0]["distinct_id"] && event["distinct_id"] != event["uuid"]);
  assert(strlen(event["uuid"]) == 36);
  assert(!telemetry::count(Stat::Panic) && !telemetry::count(Stat::SyncOk));
  puts("PASS  one report a day on the calendar connection, failures wait hours and keep their counts");
}

static void waits() {
  // A person is waiting after a tap, unless the badge never syncs by itself.
  prepare(1);
  wake(start - 1100, ploc, {{ploc,0}});
  assert(ota.reports.empty());
  cfg.syncMin = 0;
  saveSettings();
  wake(start - 1000, ploc, {{ploc,0}});
  assert(ota.reports.size() == 1);
  // Proving a new firmware goes first, and so do an alert within a minute,
  // a visible reminder and a meeting that is just starting.
  prepare(1);
  board.events = "[" + meeting(0) + "]";
  ota.probation = true;
  sync(start - 1000);
  assert(ota.reports.empty() && !ota.probation);
  for (int at : {-640, -300, 0}) {
    sync(start + at);
    assert(ota.reports.empty());
  }
  sync(start + 1900);
  assert(ota.reports.size() == 1);
  puts("PASS  reports give way to taps, alerts and a new firmware on probation");
}

static void privacy() {
  prepare(1);
  board.network = 0;
  board.events = "[" + meeting(4 * 3600, 987654321u, 1800, "Secret merger") + "]";
  sync(start - 1100);
  strlcpy(st.lastErr, "Relay: cannot read calendar someone@example.com", sizeof st.lastErr);
  sync(start + 86400);
  assert(ota.reports.size() == 2);
  for (const auto &report : ota.reports) {
    for (const char *secret : {"Home-test", "pw-test", "Secret", "someone", "example", "987654321", "-180", "ABAB"})
      assert(report.find(secret) == std::string::npos);
    JsonDocument doc;
    assert(!deserializeJson(doc, report));
    // Adding a field must be a decision. Update SETUP.md with it.
    for (JsonPair f : doc["batch"][0]["properties"].as<JsonObject>()) {
      static const char *const allowed[] = {"$geoip_disable", "version", "panic", "watchdog", "brownout",
        "sync_ok", "sync_wifi", "sync_dns", "sync_tls", "sync_http", "sync_relay", "sync_data",
        "update_failed", "update_rolled_back", "battery_per_day"};
      assert(std::any_of(std::begin(allowed), std::end(allowed), [&](const char *a) { return f.key() == a; }));
    }
  }
  puts("PASS  reports hold only the documented fields, never networks, titles or error text");
}

static void menu() {
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    prepare(-1);
    cfg.lang = lang;
    saveSettings();
    wake(start - 1100, plic, {{plic,0}, {plic,200}, {ploc,900}, {ploc,2500,700}});
    capture("share-" + std::to_string(lang), board.frames.front());
    Buttons b;
    b.down(3); b.select(); b.down(2); b.select(); b.select();  // Updates > Diagnostics
    b.down(); b.select(); b.back(); b.back();                  // Share reports
    wake(start - 1000, plic, b.presses);
    assert(board.flash.at("share") == std::vector<uint8_t>{1});
    capture("diagnostics-" + std::to_string(lang), board.frames.at(7));
    capture("share-row-" + std::to_string(lang), board.frames.at(10));
  }
  puts("PASS  question, diagnostics and the switch under Updates in six languages");
}
}  // namespace telemetryTest
