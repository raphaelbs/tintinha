// Add a Wi-Fi network or correct the weather city from a phone.
//
// 1. The badge scans nearby networks, then starts its own hotspot "Badge-XXXX"
//    with a random password and shows a QR code for it.
// 2. Scanning the QR joins the hotspot; the phone opens the setup page
//    (captive portal, or http://192.168.4.1).
// 3. You pick a network and type its password (optionally the calendar link).
// 4. The badge saves it, closes the hotspot and tests the connection.
#include <algorithm>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "app.h"

constexpr uint32_t SETUP_TIMEOUT_MS = 5 * 60 * 1000;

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
<style>body{font:17px system-ui,sans-serif;max-width:420px;margin:24px auto;padding:0 16px}
h1{font-size:22px}label{display:block;margin:16px 0 6px;font-weight:600}
input{width:100%;box-sizing:border-box;font-size:17px;padding:10px;border:1px solid #888;border-radius:8px}
button{margin-top:22px;width:100%;padding:12px;font-size:17px;border:0;border-radius:8px;background:#111;color:#fff}
small{color:#555}</style></head><body>)HTML";

static String formPage(const String &options) {
  String p = FPSTR(PAGE_HEAD);
  p += "<h1>" + String(tr(S_W_TITLE)) + "</h1><form method=post action=/save><label>" + tr(S_W_NETWORK) +
       "</label><input name=s list=n required maxlength=32 autocomplete=off placeholder=\"" + tr(S_W_PICK) +
       "\"><datalist id=n>";
  p += options;
  p += "</datalist><label>" + String(tr(S_W_PASSWORD)) +
       "</label><input name=p type=password maxlength=63 placeholder=\"" + tr(S_W_OPEN_NET) + "\"><label>" +
       tr(S_W_CAL_LINK) + " <small>" + tr(S_W_OPTIONAL) + "</small></label><input name=c type=url placeholder=\"" +
       tr(S_W_KEEP_LINK) + "\"><small>" + tr(S_W_LINK_HINT) + "</small><button>" + tr(S_W_SAVE) +
       "</button></form><p><small>" + tr(S_W_FOOTER) + "</small></p></body></html>";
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

static String nearbyNetworks() {
  // 1. Nearby networks for the page's suggestion list, strongest first, no duplicates.
  const char *scanning[] = {tr(S_LOOKING_1), tr(S_LOOKING_2)};
  drawLines(tr(S_ADD_WIFI), scanning, 2, false);
  const int found = WiFi.scanNetworks(false, false, false, 200);
  int order[32], n = 0;
  for (int r = 0; r < found && n < 32; r++) order[n++] = r;
  std::sort(order, order + n, [](int a, int b) { return WiFi.RSSI(a) > WiFi.RSSI(b); });
  String options, seen = "\n";
  int listed = 0;
  for (int i = 0; i < n && listed < 15; i++) {
    const String ssid = WiFi.SSID(order[i]);
    if (!ssid.length() || seen.indexOf("\n" + ssid + "\n") >= 0) continue;
    seen += ssid + "\n";
    options += "<option value=\"" + htmlEscape(ssid) + "\">";
    listed++;
  }
  WiFi.scanDelete();
  return options;
}

static SetupResult setupFromPhone(String *cityQuery) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  String options;
  if (!cityQuery) options = nearbyNetworks();

  // 2. Our own hotspot with a random password (no look-alike characters).
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char apName[16], apPass[9];
  snprintf(apName, sizeof apName, "Badge-%02X%02X", mac[4], mac[5]);
  static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
  for (int i = 0; i < 8; i++) apPass[i] = alphabet[esp_random() % (sizeof alphabet - 1)];
  apPass[8] = 0;

  WiFi.mode(WIFI_AP);
  WiFi.softAP(apName, apPass);
  delay(100);
  const IPAddress ip = WiFi.softAPIP();
  DNSServer dns;
  dns.start(53, "*", ip);  // every name resolves to us, so phones show the page as a login sheet
  WebServer server(80);

  bool saved = false;
  String newSsid, newPass;
  server.on("/", HTTP_GET, [&] { server.send(200, "text/html", cityQuery ? cityPage() : formPage(options)); });
  server.on("/save", HTTP_POST, [&] {
    if (cityQuery) {
      String query = server.arg("q");
      query.trim();
      if (query.length() < 2 || query.length() > 80) {
        server.send(400, "text/html", messagePage(tr(S_W_CHECK), String(tr(S_CITY_HINT)) +
                    " <a href=/>" + tr(S_W_BACK) + "</a>"));
        return;
      }
      *cityQuery = query;
      server.send(200, "text/html", messagePage(tr(S_CITY), tr(S_CITY_SENT)));
      saved = true;
      return;
    }
    const String s = server.arg("s"), p = server.arg("p"), c = server.arg("c");
    if (s.length() < 1 || s.length() > 32 || (p.length() && (p.length() < 8 || p.length() > 63))) {
      server.send(400, "text/html",
                  messagePage(tr(S_W_CHECK), String(tr(S_W_CHECK_TEXT)) + " <a href=/>" + tr(S_W_BACK) + "</a>"));
      return;
    }
    if (c.length() && !c.startsWith("https://script.google")) {
      server.send(400, "text/html",
                  messagePage(tr(S_W_CHECK_LINK), String(tr(S_W_LINK_START)) + " <a href=/>" + tr(S_W_BACK) + "</a>"));
      return;
    }
    newSsid = s;
    newPass = p;
    if (c.length()) setCalendarUrl(c.c_str());
    char msg[400];
    snprintf(msg, sizeof msg, tr(S_W_TESTING), htmlEscape(s).c_str());
    server.send(200, "text/html", messagePage(tr(S_W_SAVED), msg));
    saved = true;
  });
  server.onNotFound([&] {  // captive-portal probes (Android, iOS, Windows) land here
    server.sendHeader("Location", "http://" + ip.toString() + "/", true);
    server.send(302, "text/plain", "");
  });
  server.begin();

  char qr[64];
  snprintf(qr, sizeof qr, "WIFI:T:WPA;S:%s;P:%s;;", apName, apPass);
  char l2[48];
  snprintf(l2, sizeof l2, tr(S_OR_OPEN), ip.toString().c_str());
  const char *lines[] = {tr(S_SCAN_PHONE), l2};
  drawQrScreen(tr(cityQuery ? S_CORRECT_CITY : S_ADD_WIFI), qr, lines, 2, false);
  LOG("setup hotspot %s up\n", apName);

  SetupResult result = SetupResult::TimedOut;
  const uint32_t t0 = millis();
  uint32_t savedAt = 0, alertCheck = 0;
  while (millis() - t0 < SETUP_TIMEOUT_MS) {
    // The phone may take several minutes to join. Keep cached reminders
    // running just as they do while waiting for a key in the normal menu.
    const uint32_t elapsed = millis() - t0;
    if (elapsed >= alertCheck)
      alertCheck = elapsed + min<uint32_t>(MENU_TIMEOUT_S * 1000u, menuAlertDelayMs());
    dns.processNextRequest();
    server.handleClient();
    if (saved && !savedAt) savedAt = millis();
    if (savedAt && millis() - savedAt > 1500) {  // let the reply reach the phone
      result = SetupResult::Saved;
      break;
    }
    if (!saved && anyButton()) {
      result = SetupResult::Cancelled;
      break;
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

  // 3. Save and test.
  addNet(newSsid.c_str(), newPass.c_str());
  char l0[64];
  snprintf(l0, sizeof l0, tr(S_TESTING), newSsid.c_str());
  const char *testing[] = {l0};
  drawLines(tr(S_ADD_WIFI), testing, 1, false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(newSsid.c_str(), newPass.c_str());
  const uint32_t t1 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t1 < 15000) delay(50);
  const bool ok = WiFi.status() == WL_CONNECTED;
  if (!ok) setErr("%s", tr(WiFi.status() == WL_NO_SSID_AVAIL ? S_E_NOT_FOUND : S_E_PASS));
  wifiOff();
  char r0[96];
  snprintf(r0, sizeof r0, tr(ok ? S_CONNECTED_TO : S_SAVED_NO_JOIN), newSsid.c_str());
  const char *done[] = {r0, ok ? tr(S_IT_IS_SAVED) : st.lastErr, "", tr(S_PRESS_ANY)};
  drawLines(tr(S_ADD_WIFI), done, 4, false);
  const uint32_t t2 = millis();
  while (!anyButton() && millis() - t2 < 60000) delay(20);
  return SetupResult::Saved;
}

SetupResult runWifiSetup() { return setupFromPhone(nullptr); }
SetupResult runCitySetup(String &query) { return setupFromPhone(&query); }
