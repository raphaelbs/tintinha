// Add a Wi-Fi network from a phone.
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

static const char PAGE_HEAD[] PROGMEM = R"HTML(<!doctype html><html><head>
<meta name=viewport content="width=device-width,initial-scale=1"><title>Meeting Badge</title>
<style>body{font:17px system-ui,sans-serif;max-width:420px;margin:24px auto;padding:0 16px}
h1{font-size:22px}label{display:block;margin:16px 0 6px;font-weight:600}
input{width:100%;box-sizing:border-box;font-size:17px;padding:10px;border:1px solid #888;border-radius:8px}
button{margin-top:22px;width:100%;padding:12px;font-size:17px;border:0;border-radius:8px;background:#111;color:#fff}
small{color:#555}</style></head><body>)HTML";

static String formPage(const String &options) {
  String p = FPSTR(PAGE_HEAD);
  p += F("<h1>Add a Wi-Fi network</h1><form method=post action=/save>"
         "<label>Network</label><input name=s list=n required maxlength=32 autocomplete=off "
         "placeholder='Pick or type a name'><datalist id=n>");
  p += options;
  p += F("</datalist><label>Password</label><input name=p type=password maxlength=63 "
         "placeholder='Empty for open networks'>"
         "<label>Calendar link <small>(optional)</small></label>"
         "<input name=c type=url placeholder='Leave empty to keep the current one'>"
         "<small>Apps Script web app URL ending in ?t=TOKEN</small>"
         "<button>Save</button></form>"
         "<p><small>2.4 GHz networks only. Wi-Fi with a login page (hotels) or a username "
         "(corporate) won't work: use your phone's hotspot instead.</small></p></body></html>");
  return p;
}

static String messagePage(const char *title, const String &text) {
  String p = FPSTR(PAGE_HEAD);
  p += "<h1>" + String(title) + "</h1><p>" + text + "</p></body></html>";
  return p;
}

static bool anyButton() {
  if (digitalRead(PIN_BTN_BOOT) != LOW && digitalRead(PIN_BTN_PWR) != LOW) return false;
  delay(30);
  const bool pressed = digitalRead(PIN_BTN_BOOT) == LOW || digitalRead(PIN_BTN_PWR) == LOW;
  while (digitalRead(PIN_BTN_BOOT) == LOW || digitalRead(PIN_BTN_PWR) == LOW) delay(10);
  return pressed;
}

SetupResult runWifiSetup() {
  // 1. Nearby networks for the page's suggestion list, strongest first, no duplicates.
  const char *scanning[] = {"Looking for nearby", "networks..."};
  drawLines("Add Wi-Fi", scanning, 2, false);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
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
  server.on("/", HTTP_GET, [&] { server.send(200, "text/html", formPage(options)); });
  server.on("/save", HTTP_POST, [&] {
    const String s = server.arg("s"), p = server.arg("p"), c = server.arg("c");
    if (s.length() < 1 || s.length() > 32 || (p.length() && (p.length() < 8 || p.length() > 63))) {
      server.send(400, "text/html",
                  messagePage("Check the fields", "The name must be 1-32 characters and the password 8-63 "
                                                  "(or empty for an open network). <a href=/>Back</a>"));
      return;
    }
    if (c.length() && !c.startsWith("https://script.google")) {
      server.send(400, "text/html",
                  messagePage("Check the calendar link", "It should start with https://script.google.com. "
                                                         "<a href=/>Back</a>"));
      return;
    }
    newSsid = s;
    newPass = p;
    if (c.length()) setCalendarUrl(c.c_str());
    server.send(200, "text/html",
                messagePage("Saved", "The badge is now testing <b>" + htmlEscape(s) +
                                         "</b>. Look at its screen. You can reconnect your phone to your "
                                         "usual Wi-Fi."));
    saved = true;
  });
  server.onNotFound([&] {  // captive-portal probes (Android, iOS, Windows) land here
    server.sendHeader("Location", "http://" + ip.toString() + "/", true);
    server.send(302, "text/plain", "");
  });
  server.begin();

  char qr[64];
  snprintf(qr, sizeof qr, "WIFI:T:WPA;S:%s;P:%s;;", apName, apPass);
  char l2[32];
  snprintf(l2, sizeof l2, "or open %s", ip.toString().c_str());
  const char *lines[] = {"Scan with your phone", l2};
  drawQrScreen("Add Wi-Fi", qr, lines, 2, false);
  LOG("setup hotspot %s up\n", apName);

  SetupResult result = SetupResult::TimedOut;
  const uint32_t t0 = millis();
  uint32_t savedAt = 0;
  while (millis() - t0 < SETUP_TIMEOUT_MS) {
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

  // 3. Save and test.
  addNet(newSsid.c_str(), newPass.c_str());
  char l0[48];
  snprintf(l0, sizeof l0, "Testing %s...", newSsid.c_str());
  const char *testing[] = {l0};
  drawLines("Add Wi-Fi", testing, 1, false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(newSsid.c_str(), newPass.c_str());
  const uint32_t t1 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t1 < 15000) delay(50);
  const bool ok = WiFi.status() == WL_CONNECTED;
  if (!ok) setErr(WiFi.status() == WL_NO_SSID_AVAIL ? "Network not found" : "Wrong password?");
  wifiOff();
  char r0[48];
  snprintf(r0, sizeof r0, "%s %s", ok ? "Connected to" : "Saved, but could not join", newSsid.c_str());
  const char *done[] = {r0, ok ? "It is saved." : st.lastErr, "", "Press any button"};
  drawLines("Add Wi-Fi", done, 4, false);
  const uint32_t t2 = millis();
  while (!anyButton() && millis() - t2 < 60000) delay(20);
  return SetupResult::Saved;
}
