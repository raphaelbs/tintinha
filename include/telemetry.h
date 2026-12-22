#pragma once
// Anonymous daily report, only if the owner says yes. See SETUP.md for the
// complete list of fields. Never add names, addresses, error text or an ID.
#include <stdint.h>

namespace telemetry {
enum class Stat : uint8_t {
  Panic, Watchdog, Brownout,
  SyncOk, SyncWifi, SyncDns, SyncTls, SyncHttp, SyncRelay, SyncData,
  UpdateFailed, UpdateRolledBack,
  Count
};

void begin();       // once per boot, before anything can fail
void note(Stat s);  // counts are kept on the badge even when sharing is off
unsigned count(Stat s);  // since the last report or power loss
const char *batteryUse();  // percent per day as a range, "" if not measured

bool available();   // false in local builds, forks and anything without a key
bool enabled();
void setEnabled(bool on);  // saved right away
bool shouldAsk();   // never answered, and the calendar already works
bool due(uint32_t now);
void send(uint32_t now);   // needs Wi-Fi, one short attempt
}  // namespace telemetry
