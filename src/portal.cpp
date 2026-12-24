// Add a Wi-Fi network or correct the weather city from a phone.
//
// 1. The badge scans nearby networks, then starts its own hotspot "Badge-XXXX"
//    with a random password and shows a QR code that joins it.
// 2. Once a phone is on the hotspot, its setup page should open by itself
//    (captive portal). The badge shows a second QR code with the page's address
//    for phones that don't, and later a hint about mobile data.
// 3. You tap a network and type its password (optionally the calendar link).
// 4. The badge saves it, closes the hotspot and tests the connection.
#include <algorithm>
#include <vector>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "app.h"

constexpr uint32_t SETUP_TIMEOUT_MS = 5 * 60 * 1000;
constexpr uint32_t PHONE_WAIT_MS = 2 * 60 * 1000;  // the hotspot drains the battery, so give up without a phone
constexpr uint32_t PAGE_WAIT_MS = 20000;  // a joined phone that shows no page by then needs a hint
constexpr uint32_t PHONE_GONE_MS = 4000;  // phones drop off for a moment while they look for internet

// One access point per network, strongest first. Hidden ones have no name.
struct Nearby {
  String ssid;
  int32_t channel;
  uint8_t bssid[6];
  bool open;
};

// Browsers open spare connections and send nothing on them. The stock server
// serves one at a time and gives a silent one five seconds, enough for a phone
// to conclude that there is no page. Move on as soon as another one is waiting.
struct SetupServer : WebServer {
  using WebServer::WebServer;
  void poll() {
    if (_currentStatus == HC_WAIT_READ && millis() - _statusChange > 400 && !_currentClient.available() &&
        _server.hasClient()) {
      closeClient();
      _currentStatus = HC_NONE;
    }
    handleClient();
  }
  void page(int code, const String &html) {
    sendHeader("Cache-Control", "no-store", false);
    send(code, "text/html", html);
  }
};

static String htmlEscape(const String &s) {
  String o;
  o.reserve(s.length() + 8);
  for (char c : s) {
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

static const char PAGE_HEAD[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>Tintinha</title>
<style>body{font:17px system-ui,sans-serif;max-width:420px;margin:24px auto;padding:0 16px;color:#111;background:#fff}
h1{font-size:22px}label,summary{display:block;margin:16px 0 6px;font-weight:600}
input{width:100%;box-sizing:border-box;font-size:17px;padding:12px;border:1px solid #888;border-radius:8px}
button{margin-top:22px;width:100%;padding:14px;font-size:17px;border:0;border-radius:8px;background:#111;color:#fff}
summary{display:list-item;cursor:pointer}small{color:#555;font-weight:400}.e{padding:12px;border-radius:8px;background:#fde8e8}
.n input[type=radio]{position:absolute;opacity:0;width:0;padding:0}
.n label{margin:0;padding:13px 12px;border:1px solid #ccc;border-bottom-width:0;font-weight:400;overflow-wrap:anywhere}
.n label:first-of-type{border-radius:8px 8px 0 0}.n label:last-of-type{border-bottom-width:1px;border-radius:0 0 8px 8px}
.n :checked+label{background:#111;color:#fff}.n :focus-visible+label{outline:3px solid #48f;outline-offset:-3px}
#t{display:none;margin-top:8px}#o:checked~#t{display:block}
.c{display:flex;align-items:center;gap:8px;font-weight:400}.c input{width:20px;height:20px;margin:0}</style></head><body>)HTML";

// No script is needed to pick a network: phones may block it on a login sheet.
static String formPage(const std::vector<Nearby> &nearby, const String &chosen, const String &problem) {
  String p = FPSTR(PAGE_HEAD);
  p += "<h1>" + String(tr(S_W_TITLE)) + "</h1>";
  if (problem.length()) p += "<p class=e>" + htmlEscape(problem) + "</p>";
  p += "<form method=post action=/save><div class=n>";
  int listed = 0;
  bool checked = false;
  for (const Nearby &ap : nearby) {
    if (!ap.ssid.length() || listed == 15) continue;
    const String id = String("r") + listed++, name = htmlEscape(ap.ssid);
    p += "<input type=radio name=s required id=" + id + " value=\"" + name + "\"";
    if (ap.ssid == chosen) p += " checked", checked = true;
    p += "><label for=" + id + ">" + name + "</label>";
  }
  const bool other = !listed || (chosen.length() && !checked);
  p += "<input type=radio name=s required id=o value=\"\"" + String(other ? " checked" : "") + "><label for=o>" +
       tr(S_W_OTHER) + "</label><input id=t name=t maxlength=32 autocomplete=off autocapitalize=off placeholder=\"" +
       tr(S_W_NAME) + "\" value=\"" + (other ? htmlEscape(chosen) : String()) + "\"></div><label for=p>" +
       tr(S_W_PASSWORD) + "</label><input id=p name=p type=password maxlength=63 autocomplete=off autocapitalize=off "
       "placeholder=\"" + tr(S_W_OPEN_NET) + "\"><label class=c><input type=checkbox "
       "onclick=\"document.getElementById('p').type=this.checked?'text':'password'\">" + tr(S_W_SHOW) +
       "</label><details" + (calendarUrl() ? "" : " open") + "><summary>" + tr(S_W_CAL_LINK) + " <small>" +
       tr(S_W_OPTIONAL) + "</small></summary><input name=c type=url placeholder=\"" + tr(S_W_KEEP_LINK) + "\"><small>" +
       tr(S_W_LINK_HINT) + "</small></details><button>" + tr(S_W_CONNECT) + "</button></form><p><small>" +
       tr(S_W_FOOTER) + "</small></p></body></html>";
  return p;
}

static String messagePage(const char *title, const String &text) {
  String p = FPSTR(PAGE_HEAD);
  p += "<h1>" + String(title) + "</h1><p>" + text + "</p></body></html>";
  return p;
}

static String cityPage() {
  String p = FPSTR(PAGE_HEAD);
  p += "<h1>" + String(tr(S_CORRECT_CITY)) + "</h1><p>" + tr(S_CITY_HINT) +
       "</p><form method=post action=/save><label for=q>" + tr(S_CITY) +
       "</label><input id=q name=q required minlength=2 maxlength=80 autocomplete=address-level2>"
       "<button>" + tr(S_SEARCH) + "</button></form><p><small>Open-Meteo · GeoNames</small></p></body></html>";
  return p;
}

static bool anyButton() {
  if (digitalRead(PIN_BTN_BOOT) != LOW && digitalRead(PIN_BTN_PWR) != LOW) return false;
  delay(30);
  const bool pressed = digitalRead(PIN_BTN_BOOT) == LOW || digitalRead(PIN_BTN_PWR) == LOW;
  while (digitalRead(PIN_BTN_BOOT) == LOW || digitalRead(PIN_BTN_PWR) == LOW) delay(10);
  return pressed;
}

static std::vector<Nearby> scanNearby() {
  const int found = WiFi.scanNetworks(false, true, false, 200);
  int order[32], n = 0;
  for (int r = 0; r < found && n < 32; r++) order[n++] = r;
  std::sort(order, order + n, [](int a, int b) { return WiFi.RSSI(a) > WiFi.RSSI(b); });
  std::vector<Nearby> nearby;
  for (int i = 0; i < n; i++) {
    Nearby ap{WiFi.SSID(order[i]), WiFi.channel(order[i]), {}, WiFi.encryptionType(order[i]) == WIFI_AUTH_OPEN};
    memcpy(ap.bssid, WiFi.BSSID(order[i]), sizeof ap.bssid);
    const bool seen = ap.ssid.length() && std::any_of(nearby.begin(), nearby.end(), [&](const Nearby &other) {
      return other.ssid == ap.ssid;
    });
    if (!seen) nearby.push_back(ap);
  }
  WiFi.scanDelete();
  return nearby;
}

static int savedNet(const String &ssid) {
  for (int i = 0; i < netCount(); i++)
    if (ssid == netAt(i).ssid) return i;
  return -1;
}

static void progressLine(Str text, const char *ssid) {
  char line[64];
  snprintf(line, sizeof line, tr(text), ssid);
  const char *lines[] = {line};
  drawLines(tr(S_ADD_WIFI), lines, 1, false);
}

static void showConnected(const char *ssid) {
  progressLine(S_CONNECTED_TO, ssid);
  const uint32_t t0 = millis();
  while (!anyButton() && millis() - t0 < 1500) delay(20);
}

// The badge may simply be back at the office. A hidden network shows no name,
// but the access point used last time still has the same address.
static bool rejoinSaved(const std::vector<Nearby> &nearby) {
  int tries = 0;
  for (const Nearby &ap : nearby) {
    int net = ap.ssid.length() ? savedNet(ap.ssid) : -1;
    if (!ap.ssid.length() && st.netIdx < netCount() && !memcmp(ap.bssid, st.bssid, sizeof st.bssid)) net = st.netIdx;
    if (net < 0) continue;
    progressLine(S_TESTING, netAt(net).ssid);
    const bool ok = joinNet(net, 8000, ap.channel, ap.bssid);
    wifiOff();
    if (ok) {
      showConnected(netAt(net).ssid);
      return true;
    }
    if (++tries == 2) break;
  }
  return false;
}

static SetupResult setupFromPhone(String *cityQuery, SetupStart start) {
  static String chosen, problem;  // from a network that didn't work, for the next try
  if (start != SetupStart::Retry) chosen = problem = "";
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  std::vector<Nearby> nearby;
  if (!cityQuery) {
    const char *scanning[] = {tr(S_LOOKING_1), tr(S_LOOKING_2)};
    drawLines(tr(S_ADD_WIFI), scanning, 2, false);
    nearby = scanNearby();
    if (start == SetupStart::Rejoin && calendarUrl() && rejoinSaved(nearby)) return SetupResult::Saved;
  }

  // Our own hotspot with a random password (no look-alike characters). Trying
  // again keeps the password, so the phone can come back by itself.
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char apName[16];
  static char apPass[9];
  snprintf(apName, sizeof apName, "Badge-%02X%02X", mac[4], mac[5]);
  static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
  if (start != SetupStart::Retry)
    for (int i = 0; i < 8; i++) apPass[i] = alphabet[esp_random() % (sizeof alphabet - 1)];

  // Some phones, Samsung's among them, only open the page of a hotspot with a public address.
  const IPAddress ip(4, 3, 2, 1);
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0), IPAddress(4, 3, 2, 2), ip);
  WiFi.softAP(apName, apPass);
  delay(100);
  WiFi.AP.enableDhcpCaptivePortal();  // newer phones learn about the page as they join
  DNSServer dns;
  dns.start(53, "*", ip);  // every name resolves to us, so phones show the page as a login sheet
  SetupServer server(80);

  bool saved = false, opened = false;
  String newSsid, newPass;
  server.on("/", HTTP_GET, [&] {
    opened = true;
    server.page(200, cityQuery ? cityPage() : formPage(nearby, chosen, problem));
  });
  server.on("/save", HTTP_POST, [&] {
    if (cityQuery) {
      String query = server.arg("q");
      query.trim();
      if (query.length() < 2 || query.length() > 80) {
        server.page(400, messagePage(tr(S_W_CHECK), String(tr(S_CITY_HINT)) +
                    " <a href=/>" + tr(S_W_BACK) + "</a>"));
        return;
      }
      *cityQuery = query;
      server.page(200, messagePage(tr(S_CITY), tr(S_CITY_SENT)));
      saved = true;
      return;
    }
    String s = server.arg("s"), p = server.arg("p");
    const String c = server.arg("c");
    if (!s.length()) s = server.arg("t");
    const int known = savedNet(s);
    const auto ap = std::find_if(nearby.begin(), nearby.end(), [&](const Nearby &n) { return n.ssid == s; });
    const bool open = ap != nearby.end() && ap->open;
    if (!p.length() && !open && known >= 0) p = netAt(known).pass;  // only the link changed
    if (s.length() < 1 || s.length() > 32 || (p.length() ? p.length() < 8 || p.length() > 63 : !open && ap != nearby.end())) {
      server.page(400, messagePage(tr(S_W_CHECK), String(tr(S_W_CHECK_TEXT)) + " <a href=/>" + tr(S_W_BACK) + "</a>"));
      return;
    }
    if (c.length() && !c.startsWith("https://script.google")) {
      server.page(400, messagePage(tr(S_W_CHECK_LINK), String(tr(S_W_LINK_START)) + " <a href=/>" + tr(S_W_BACK) + "</a>"));
      return;
    }
    newSsid = s;
    newPass = p;
    if (c.length()) setCalendarUrl(c.c_str());
    char msg[400];
    snprintf(msg, sizeof msg, tr(S_W_TESTING), htmlEscape(s).c_str());
    server.page(200, messagePage(tr(S_W_SAVED), msg));
    saved = true;
  });
  server.onNotFound([&] {  // captive-portal probes (Android, iOS, Windows) land here
    server.sendHeader("Location", "http://" + ip.toString() + "/", true);
    server.send(302, "text/plain", "");
  });
  server.begin();

  char joinCode[64], url[24];
  snprintf(joinCode, sizeof joinCode, "WIFI:T:WPA;S:%s;P:%s;;", apName, apPass);
  snprintf(url, sizeof url, "http://%s", ip.toString().c_str());
  enum class Step { Join, Open, Help } step = Step::Join;
  auto showStep = [&] {
    char title[48], hotspot[48], address[48];
    snprintf(title, sizeof title, "%s %d/2", tr(cityQuery ? S_CORRECT_CITY : S_ADD_WIFI), step == Step::Join ? 1 : 2);
    snprintf(hotspot, sizeof hotspot, tr(S_JOIN_HOTSPOT), apName);
    snprintf(address, sizeof address, tr(S_OR_OPEN), url + strlen("http://"));
    const char *join[] = {tr(S_SCAN_PHONE), hotspot};
    const char *open[] = {tr(S_PHONE_JOINED), tr(S_PAGE_OPENS), tr(S_NOT_OPEN), address};
    const char *help[] = {tr(S_PHONE_JOINED), tr(S_DATA_OFF_1), tr(S_DATA_OFF_2), address};
    if (step == Step::Join) drawQrScreen(title, joinCode, join, 2, false);
    else drawQrScreen(title, url, step == Step::Open ? open : help, 4, false);
  };
  showStep();
  LOG("setup hotspot %s up\n", apName);

  SetupResult result = SetupResult::TimedOut;
  const uint32_t t0 = millis();
  uint32_t savedAt = 0, alertCheck = 0, seenAt = 0, joinedAt = 0;
  while (millis() - t0 < SETUP_TIMEOUT_MS) {
    // The phone may take several minutes to join. Keep cached reminders
    // running just as they do while waiting for a key in the normal menu.
    const uint32_t elapsed = millis() - t0;
    if (elapsed >= alertCheck)
      alertCheck = elapsed + min<uint32_t>(MENU_TIMEOUT_S * 1000u, menuAlertDelayMs());
    dns.processNextRequest();
    server.poll();
    if (saved && !savedAt) savedAt = millis();
    if (savedAt && millis() - savedAt > 1500) {  // let the reply reach the phone
      result = SetupResult::Saved;
      break;
    }
    if (!saved && anyButton()) {
      result = SetupResult::Cancelled;
      break;
    }
    const uint32_t at = millis();
    if (step == Step::Join && at - (seenAt ? seenAt : t0) > PHONE_WAIT_MS) break;
    Step next = step;
    if (WiFi.softAPgetStationNum() > 0) {
      seenAt = at;
      if (step == Step::Join) next = Step::Open, joinedAt = at;
      else if (step == Step::Open && !opened && at - joinedAt > PAGE_WAIT_MS) next = Step::Help;
    } else if (step != Step::Join && at - seenAt > PHONE_GONE_MS) {
      next = Step::Join;
      opened = false;
    }
    if (next != step && !saved) {
      step = next;
      showStep();
    }
    delay(2);
  }
  server.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  wifiOff();

  if (result != SetupResult::Saved) {
    LOG("setup %s\n", result == SetupResult::Cancelled ? "cancelled" : "timed out");
    return result;
  }

  // City lookup happens on the badge, after this temporary AP has closed.
  if (cityQuery) return result;

  addNet(newSsid.c_str(), newPass.c_str());
  progressLine(S_TESTING, newSsid.c_str());
  const bool ok = joinNet(0, 15000);
  wifiOff();
  if (!ok) {
    chosen = newSsid;
    problem = newSsid + ": " + st.lastErr;
    return SetupResult::NotJoined;
  }
  chosen = problem = "";
  showConnected(newSsid.c_str());
  return SetupResult::Saved;
}

SetupResult runWifiSetup(SetupStart start) { return setupFromPhone(nullptr, start); }
SetupResult runCitySetup(String &query) { return setupFromPhone(&query, SetupStart::New); }
