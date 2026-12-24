// Saved Wi-Fi networks (NVS) and connecting to the best one nearby.
//
// Fast path: the access point + channel used last time (no scan).
// Otherwise: one scan, then the saved networks that are visible, strongest first.
#include <algorithm>
#include <WiFi.h>
#include <Preferences.h>
#include "app.h"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

static WifiNet nets[MAX_NETS];
static int nNets = 0;
static char calUrl[220];
static Preferences prefs;

static void saveNetworks() {
  prefs.begin("badge", false);
  prefs.putBytes("nets", nets, nNets * sizeof(WifiNet));
  prefs.putString("url", calUrl);
  prefs.end();
}

// secrets.h values are imported once each time they change (i.e. after flashing
// with new values); changes made from the phone stick until then.
void loadNetworks() {
  String url, seedSsid, seedUrl;
  if (prefs.begin("badge", true)) {
    if (prefs.isKey("nets")) nNets = prefs.getBytes("nets", nets, sizeof nets) / sizeof(WifiNet);
    if (prefs.isKey("url")) url = prefs.getString("url");
    if (prefs.isKey("seedSsid")) seedSsid = prefs.getString("seedSsid");
    if (prefs.isKey("seedUrl")) seedUrl = prefs.getString("seedUrl");
    prefs.end();
  }
  strlcpy(calUrl, url.c_str(), sizeof calUrl);

  const String secretSsid = String(WIFI_SSID) + "\n" + WIFI_PASS;
  const bool realSsid = strlen(WIFI_SSID) && strcmp(WIFI_SSID, "your-wifi-name") != 0;
  const bool realUrl = !strstr(CALENDAR_URL, "DEPLOYMENT_ID");
  if (realSsid && secretSsid != seedSsid) {
    LOG("importing Wi-Fi %s from secrets.h\n", WIFI_SSID);
    addNet(WIFI_SSID, WIFI_PASS);
  }
  if (realUrl && seedUrl != CALENDAR_URL) {
    LOG("importing calendar link from secrets.h\n");
    setCalendarUrl(CALENDAR_URL);
  }
  if ((realSsid && secretSsid != seedSsid) || (realUrl && seedUrl != CALENDAR_URL)) {
    prefs.begin("badge", false);
    if (realSsid) prefs.putString("seedSsid", secretSsid);
    if (realUrl) prefs.putString("seedUrl", CALENDAR_URL);
    prefs.end();
  }
}

int netCount() { return nNets; }
const WifiNet &netAt(int i) { return nets[i]; }

// Adds or updates a network and puts it first in the list.
void addNet(const char *ssid, const char *pass) {
  int i = 0;
  while (i < nNets && strcmp(nets[i].ssid, ssid) != 0) i++;
  if (i == nNets) {
    if (nNets == MAX_NETS) weather::forget(nets[MAX_NETS - 1].ssid);
    i = nNets < MAX_NETS ? nNets++ : MAX_NETS - 1;
  }
  memmove(&nets[1], &nets[0], i * sizeof(WifiNet));
  strlcpy(nets[0].ssid, ssid, sizeof nets[0].ssid);
  strlcpy(nets[0].pass, pass, sizeof nets[0].pass);
  st.wifiCached = false;
  saveNetworks();
}

void forgetNet(int i) {
  if (i < 0 || i >= nNets) return;
  weather::forget(nets[i].ssid);
  memmove(&nets[i], &nets[i + 1], (nNets - i - 1) * sizeof(WifiNet));
  nNets--;
  st.wifiCached = false;
  saveNetworks();
}

const char *calendarUrl() {
  if (!strstr(calUrl, "script.google") || strstr(calUrl, "DEPLOYMENT_ID")) return nullptr;
  return calUrl;
}

bool hasCalendar() { return calendarUrl(); }

void setCalendarUrl(const char *url) {
  strlcpy(calUrl, url, sizeof calUrl);
  saveNetworks();
}

static wl_status_t failure = WL_DISCONNECTED;  // before tryNet disconnects

static bool tryNet(int i, int32_t channel, const uint8_t *bssid, uint32_t timeoutMs) {
  LOG("Wi-Fi: trying %s (ch %ld)\n", nets[i].ssid, channel);
  WiFi.begin(nets[i].ssid, nets[i].pass, channel, bssid, true);
  const uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(20);
  if (WiFi.status() == WL_CONNECTED) {
    LOG("Wi-Fi: connected in %lums\n", millis() - t0);
    memcpy(st.bssid, WiFi.BSSID(), 6);
    st.channel = WiFi.channel();
    st.netIdx = i;
    st.wifiCached = true;
    return true;
  }
  failure = WiFi.status();
  WiFi.disconnect();
  delay(50);
  return false;
}

bool connectWifi() {
  if (nNets == 0) {
    setErr("%s", tr(S_E_NO_WIFI));
    return false;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);

  if (st.wifiCached && st.netIdx < nNets && tryNet(st.netIdx, st.channel, st.bssid, 5000)) return true;
  st.wifiCached = false;

  // One scan, then saved networks that are in range, strongest first.
  struct Cand { int net, rssi, ch; uint8_t bssid[6]; };
  Cand cands[MAX_NETS];
  int nc = 0;
  const int found = WiFi.scanNetworks(false, true, false, 300);  // phones in power save answer slowly
  bool hidden = false;
  for (int r = 0; r < found; r++) {
    LOG("  seen: %s (ch %ld, %d dBm)\n", WiFi.SSID(r).c_str(), WiFi.channel(r), WiFi.RSSI(r));
    hidden |= !WiFi.SSID(r).length();
    for (int i = 0; i < nNets; i++) {
      if (WiFi.SSID(r) != nets[i].ssid) continue;
      int c = 0;
      while (c < nc && cands[c].net != i) c++;
      if (c == nc) nc++;
      else if (cands[c].rssi >= WiFi.RSSI(r)) continue;
      cands[c] = {i, WiFi.RSSI(r), (int)WiFi.channel(r), {}};
      memcpy(cands[c].bssid, WiFi.BSSID(r), 6);
    }
  }
  WiFi.scanDelete();
  std::sort(cands, cands + nc, [](const Cand &a, const Cand &b) { return a.rssi > b.rssi; });
  LOG("Wi-Fi: scan saw %d networks, %d saved\n", found, nc);

  for (int c = 0; c < nc; c++)
    if (tryNet(cands[c].net, cands[c].ch, cands[c].bssid, 10000)) return true;

  // Nothing saved showed up (slow hotspot, hidden SSID): let the Wi-Fi stack do its own
  // full search for the networks most likely to be around. That keeps the radio on for
  // 8 s per network. An offline badge retries all day, so after the first failure try
  // a single one, and only if the scan saw a network without a name.
  if (nc == 0 && (hidden || !st.fails)) {
    const int first = st.netIdx < nNets ? st.netIdx : 0;  // last one that worked first
    for (int k = 0; k < min(nNets, st.fails ? 1 : 3); k++)
      if (tryNet((first + k) % nNets, 0, nullptr, 8000)) return true;
  }

  setErr("%s", tr(nc ? S_E_WRONG_PASS : S_E_NONE_NEAR));
  return false;
}

bool joinNet(int i, uint32_t timeoutMs, int32_t channel, const uint8_t *bssid) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  if (tryNet(i, channel, bssid, timeoutMs)) return true;
  setErr("%s", tr(failure == WL_NO_SSID_AVAIL ? S_E_NOT_FOUND : S_E_PASS));
  return false;
}

void wifiOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}
