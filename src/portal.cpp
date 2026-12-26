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

// One request brings the whole page: the phone has no internet, and a login
// sheet may block scripts and storage. The look follows web/site/theme.css. The
// pixel corners are shadows on four sides, so a focus ring is never cut off.
static const char PAGE_HEAD[] PROGMEM = R"HTML(><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><meta name="color-scheme" content="light dark"><title>Tintinha</title>
<style>:root{--e:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 11' shape-rendering='crispEdges' fill='%23718eaa' fill-rule='evenodd'%3E%3Cpath d='M4 0h1v2h1v2h1v1h1v1h1v3H8v1H7v1H2v-1H1V9H0V6h1V5h1V4h1V2h1zM4 3h1v1h1v1h1v1h1v3H7v1H2V9H1V6h1V5h1V4h1z'/%3E%3C/svg%3E");
--f:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 11' shape-rendering='crispEdges' fill='%23ff783b'%3E%3Cpath d='M4 0h1v2h1v2h1v1h1v1h1v3H8v1H7v1H2v-1H1V9H0V6h1V5h1V4h1V2h1z'/%3E%3C/svg%3E");
--i:#1c2733;--m:#576776;--p:#fff;--s:#e3effa;--g:#bfd3e6;--l:#dfe5ea;--b:#275fa7}
body{margin:0;font:17px/1.4 system-ui,sans-serif;color:var(--i);background:var(--p)}
header{background:var(--s) radial-gradient(var(--g) 1px,transparent 1.3px) 0 0/18px 18px}
header>div,main{display:flex;max-width:460px;margin:auto;padding:6px 16px 0;box-sizing:border-box}
header>div{gap:20px;align-items:flex-end;justify-content:space-between}main{display:block;padding:8px 16px 32px}
.a{flex:1;min-width:0;align-self:stretch;display:flex;flex-direction:column}
[hidden]{display:none!important}.h{display:flex;align-items:center;justify-content:space-between;gap:8px;min-height:44px;margin-bottom:auto}
.w{width:78px;height:18px;stroke:var(--i)}#y{margin:0;padding:10px 0;font:650 17px/24px system-ui,sans-serif;color:inherit;background:none;border:0}#y svg{width:14px;height:14px;margin-right:6px;fill:currentColor}
.s{display:flex;gap:5px}.s i{width:14px;height:17px;background:var(--e) 0 0/100% 100%}.s .f{background-image:var(--f)}
.b{position:relative;margin:10px 4px 13px;padding:10px 12px;color:#1c2733;background:#fff;box-shadow:0 -4px #1c2733,0 4px #1c2733,-4px 0 #1c2733,4px 0 #1c2733;overflow-wrap:anywhere}
.b svg{position:absolute;right:-24px;bottom:16px;width:24px;height:28px;fill:#fff}
h1{margin:0;font-size:21px;line-height:1.2;text-wrap:balance;-webkit-hyphens:auto;hyphens:auto}h1 b{color:#b8420c;-webkit-hyphens:none;hyphens:none}.e{margin:4px 0 0;font-size:16px;line-height:1.3}
img{display:block;width:46%;max-width:177px;height:auto;image-rendering:pixelated;mix-blend-mode:multiply}
.k>div{flex-direction:column;align-items:center;gap:0;min-height:68vh}.k .a{align-items:center}
.k img{width:236px;max-width:100%}.k .b{padding:12px 16px}.k .b svg{right:50%;bottom:-27px;margin-right:-12px;transform:rotate(90deg)}
label,summary{display:block;margin:20px 0 8px;font-weight:650}
input{font:inherit;color:inherit;background:var(--p);width:calc(100% - 6px);box-sizing:border-box;margin:3px;padding:12px;border:0;border-radius:0;box-shadow:0 -3px var(--m),0 3px var(--m),-3px 0 var(--m),3px 0 var(--m);-webkit-appearance:none;appearance:none}
::placeholder{color:var(--m);opacity:1}:focus-visible{outline:3px solid var(--b);outline-offset:5px}
#g,.r{display:block;box-sizing:border-box;width:calc(100% - 8px);margin:13px 4px 20px;padding:14px;font:650 18px/1.3 system-ui,sans-serif;text-align:center;text-decoration:none;color:#1c2733;background:#ff783b;border:0;border-radius:0;box-shadow:0 -4px #ff783b,0 4px #ff783b,-4px 0 #ff783b,4px 0 #ff783b}
.n input[type=radio]{position:absolute;opacity:0;width:0;padding:0}
#k{display:block;width:100%;padding:12px;margin:0 0 12px;font:650 17px/24px system-ui,sans-serif;color:inherit;background:none;border:0;text-decoration:underline 2px #ff783b;text-underline-offset:5px}
.n label{margin:0;padding:14px 12px 14px 48px;border-bottom:2px solid var(--l);font-weight:500;overflow-wrap:anywhere;background:var(--e) no-repeat 16px 14px/18px 22px}
.n :checked+label{font-weight:650;background-color:var(--s);background-image:var(--f)}
#m.m{margin:8px 0 6px;padding:4px 0 4px 28px;background:var(--f) no-repeat 0 5px/18px 22px;overflow-wrap:anywhere}
.n :focus-visible+label{outline:3px solid var(--b);outline-offset:-3px}
#t{display:none;margin:14px 3px 6px;scroll-margin-bottom:110px}#o:checked~#t{display:block}
.c{display:flex;align-items:center;gap:12px;margin:6px 0 0;padding:9px 0;font-weight:500}.c input{width:22px;height:22px;margin:0;padding:0;box-shadow:none;-webkit-appearance:auto;appearance:auto;accent-color:var(--b)}
summary{display:list-item;margin:0;padding:10px 0;cursor:pointer}small{color:var(--m);font-size:15px;font-weight:400}input+small{display:block;margin-top:10px}#z{display:block;margin-top:14px}
.j{display:flex;flex-direction:column}.j #c{order:1}.j #c[open]{order:0}
@media(prefers-color-scheme:dark){:root{--i:#e8eef3;--m:#a5b4c1;--p:#131a21;--s:#2f4357;--g:#4b667f;--l:#283540;--b:#8bb8f2}img{filter:invert(1) hue-rotate(180deg);mix-blend-mode:screen}}
@media(max-width:359px){header>div{gap:18px}.b{padding:10px}h1{font-size:18px}header:not(.k) img{width:42%}}</style></head><body>)HTML";

// Her drawing goes in the page as a one-bit BMP, the badge's own format plus a
// header. Phones read it and it costs no flash. Rows run upward, in 4-byte steps.
static void addDrawing(String &p, PhoneScene scene, bool shown) {
  const Drawing art = phoneDrawing(scene);
  const int bytes = (art.width + 7) / 8, row = (bytes + 3) & ~3;
  const uint16_t size = 62 + row * art.height;
  const uint8_t header[62] = {'B', 'M', uint8_t(size), uint8_t(size >> 8), 0, 0, 0, 0, 0, 0, 62, 0, 0, 0,
                              40, 0, 0, 0, uint8_t(art.width), 0, 0, 0, uint8_t(art.height), 0, 0, 0, 1, 0, 1, 0,
                              0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                              0xff, 0xff, 0xff, 0, 0x33, 0x27, 0x1c, 0};  // paper, ink (blue first)
  auto at = [&](int i) -> uint8_t {
    if (i < 62) return header[i];
    if (i >= size) return 0;
    const int x = (i - 62) % row, y = art.height - 1 - (i - 62) / row;
    return x < bytes ? art.bits[y * bytes + x] : 0;
  };
  p += String("<img id=i") + int(scene) + (shown ? "" : " hidden") + " alt=\"\" src=\"data:image/bmp;base64,";
  static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for (int i = 0; i < size; i += 3) {
    const uint32_t group = at(i) << 16 | at(i + 1) << 8 | at(i + 2);
    for (int shift = 18, n = 0; n < 4; n++, shift -= 6) p += i + n > size ? '=' : digits[group >> shift & 63];
  }
  p += "\">";
}

// She says the first words of every page. A page with nothing to fill in shows her
// larger. The script swaps in the other drawings and words, `trouble` being the step
// these ones belong to.
static String pageTop(std::initializer_list<PhoneScene> scenes, const String &words, bool large, int trouble = -1) {
  static const char *const codes[] = {"en", "pt-BR", "es", "fr", "de", "zh-CN"};
  static_assert(sizeof codes / sizeof codes[0] == LANG_COUNT);
  String p;
  p.reserve(8000 + 2600 * scenes.size());
  p += "<!doctype html><html lang=";
  p += codes[cfg.lang < LANG_COUNT ? cfg.lang : 0];
  p += FPSTR(PAGE_HEAD);
  p += large ? "<header class=k>" : "<header>";
  p += "<div><div class=a><div class=h><svg id=u class=w viewBox=\"0 0 26 6\" shape-rendering=crispEdges role=img aria-label=Tintinha>"
       "<path d=\"M0 1.5h3M1.5 2v4M4.5 0v1m0 1v4M6.5 6V2m.5.5h1m.5.5v3M10.5 1v4m.5-2.5h1m-1 3h1M13.5 0v1m0 1v4M15.5 6V2"
       "m.5.5h1m.5.5v3M19.5 1v5m.5-3.5h1m.5.5v3M23.5 3v2m.5-2.5h1m0 3h-1m1.5.5V2\"/></svg><button type=button id=y hidden><svg viewBox=\"0 0 7 7\" shape-rendering=crispEdges aria-hidden=true>"
       "<path d=\"M3 0h1v2h3v3H4v2H3V6H2V5H1V4H0V3h1V2h1V1h1z\"/></svg>" + String(tr(S_W_BACK)) +
       "</button><span id=s class=s role=img></span></div><div class=b><div id=w aria-live=polite data-p=" + (String("") + trouble) + ">";
  p += words;
  p += "</div><svg viewBox=\"0 0 6 7\" shape-rendering=crispEdges aria-hidden=true><path fill=#1c2733 d=\"M6 3H5V2H3V1H1V0H0v7h1V6h2"
       "V5h2V4h1z\"/><path d=\"M5 3H3V2H1V1H0v5h1V5h2V4h2z\"/></svg></div></div>";
  bool shown = true;
  for (PhoneScene scene : scenes) addDrawing(p, scene, shown), shown = false;
  p += "</div></header><main>";
  return p;
}

static String heading(const char *words) { return "<h1>" + String(words) + "</h1>"; }

static int savedNet(const String &ssid) {
  for (int i = 0; i < netCount(); i++)
    if (ssid == netAt(i).ssid) return i;
  return -1;
}

// Turns the form into steps: the network, its password and, on a badge without
// one, the calendar link. Nothing loads in between, so the hotspot may drop, and
// the form goes out whole at the end. Written for old browsers. Without scripts
// every step shows at once, on one page that works the same.
// a, b, d: steps   w: her words   y: back   g: button   k: skip   s: drops
// m: label with the network's name   o, t: another network   l: calendar link
static const char STEPS[] PROGMEM = R"HTML(<script>(function(){var D=document,f=D.forms[0],n,i,arrow,typed,X=function(e){return D.getElementById(e)},
a=X('a'),b=X('b'),d=X('d'),w=X('w'),g=X('g'),k=X('k'),o=X('o'),t=X('t'),c=X('c'),p=X('p'),l=X('l'),q=d?[a,b,d]:[a,b],end=g.innerHTML,said=w.innerHTML,trouble=w.getAttribute('data-p')
function kind(){var r=a.querySelector(':checked');return r&&r.getAttribute('data-k')}
function net(){var r=a.querySelector(':checked');return r?r.value||t.value:''}
var failed=net()
function show(to,still){n=to;var free=kind()=='o',sorry=trouble==n&&net()==failed,e,m=D.images
for(i=0;i<q.length;i++){q[i].hidden=i!=n;X('s').children[i].className=i>n?'':'f'}
X('s').setAttribute('aria-label',n+1+'/'+q.length)
w.innerHTML=sorry?said:'<h1>'+q[n].getAttribute(n==1&&free?'data-o':'data-w')+'</h1>'
e=sorry&&X('i4')||X('i'+n)||X('i0')||X('i1')
for(i=0;i<m.length;i++)m[i].hidden=m[i]!=e
X('u').style.display=n?'none':'';X('y').hidden=!n;if(c)c.hidden=!n;X('z').hidden=n>0;k.hidden=q[n]!=d
g.hidden=!n&&!o.checked;g.innerHTML=n<q.length-1?g.getAttribute('data-n'):end;t.required=o.checked
if(n){if(typed!=net()){typed=net();p.value=''}
X('m').textContent=typed;X('m').className='m';X('x').hidden=free;p.required=kind()=='p'
p.placeholder=p.getAttribute('data-'+kind())||''}
if(d)l.required=true
scrollTo(0,0);if(!still)(n?n>1?l:free?g:p:a.querySelector(':checked')).focus()}
function go(by){show(n+by+(d&&n+by==1&&kind()=='o'?by:0))}
for(i=0;i<q.length;i++)X('s').appendChild(D.createElement('i'))
a.onkeydown=function(e){arrow=/Arrow/.test(e.key)};a.onkeyup=function(){arrow=0}
a.onclick=function(e){if(e.target.type!='radio')return;t.required=o.checked;g.hidden=!arrow&&!o.checked;if(!arrow)o.checked?t.focus():go(1)}
X('y').onclick=function(){go(-1)}
k.onclick=function(){l.value='';l.required=false}
f.noValidate=true;f.className='j';f.onsubmit=function(){var e=(n<q.length-1?q[n]:f).querySelectorAll('input');if(c&&l.value)c.open=true
for(i=0;i<e.length;i++)if(e[i].reportValidity&&!e[i].reportValidity())return false
if(n<q.length-1){go(1);return false}}
show(trouble>0?1:0,trouble<1)})()</script>)HTML";

static String formPage(const std::vector<Nearby> &nearby, const String &chosen, const String &problem) {
  const bool link = calendarUrl(), failed = problem.length();
  const bool missing = problem == tr(S_E_NOT_FOUND);  // the name may be wrong, not the password
  const PhoneScene first = failed ? PhoneScene::Trouble : PhoneScene::Wifi;
  const PhoneScene second = failed && !missing ? PhoneScene::Wifi : PhoneScene::Password;
  const String words = failed ? heading(tr(S_NO_JOIN)) + "<p class=e>" + htmlEscape(problem) + "</p>" : heading(tr(S_W_TITLE));
  const int trouble = !failed ? -1 : missing ? 0 : 1;
  String p = link ? pageTop({first, second}, words, false, trouble)
                  : pageTop({first, second, PhoneScene::Calendar}, words, false, trouble);
  p += "<form method=post action=/save><div class=n id=a data-w=\"" + String(tr(S_W_TITLE)) + "\">";
  int listed = 0;
  bool checked = false;
  for (const Nearby &ap : nearby) {
    if (!ap.ssid.length() || listed == 15) continue;
    const String id = String("r") + listed++, name = htmlEscape(ap.ssid);
    const bool again = ap.ssid == chosen;
    // o: open. s: its password is saved, and worked as far as we know. p: needs one.
    p += "<input type=radio name=s required id=" + id + " value=\"" + name + "\" data-k=" +
         (ap.open ? "o" : !again && savedNet(ap.ssid) >= 0 ? "s" : "p");
    if (again) p += " checked", checked = true;
    p += "><label for=" + id + ">" + name + "</label>";
  }
  const bool other = !listed || (chosen.length() && !checked);
  p += "<input type=radio name=s required id=o value=\"\" data-k=t" + String(other ? " checked" : "") + "><label for=o>" +
       tr(S_W_OTHER) + "</label><input id=t name=t maxlength=32 autocomplete=off autocapitalize=off aria-label=\"" +
       tr(S_W_NAME) + "\" placeholder=\"" + tr(S_W_NAME) + "\" value=\"" + (other ? htmlEscape(chosen) : String()) +
       "\"></div><div id=b data-w=\"" + tr(S_W_ASK_PASS) + "\" data-o=\"" + tr(S_W_NO_PASS) + "\"><label id=m for=p>" +
       tr(S_W_PASSWORD) + "</label><div id=x><input id=p name=p type=password minlength=8 maxlength=63 autocomplete=off "
       "autocapitalize=off aria-label=\"" + tr(S_W_PASSWORD) + "\" placeholder=\"" + tr(S_W_OPEN_NET) + "\" data-t=\"" +
       tr(S_W_OPEN_NET) + "\" data-s=\"" + tr(S_W_KEEP_PASS) + "\"><label class=c><input type=checkbox "
       "onclick=\"document.getElementById('p').type=this.checked?'text':'password'\">" + tr(S_W_SHOW) +
       "</label><noscript><style>.c{display:none}</style></noscript></div>";
  // The badge can't show a meeting without the link, so it gets a step of its own
  // until there is one. After that it stays folded, under the button until it is opened.
  p += link ? "</div><details id=c><summary>" : "</div><div id=d data-w=\"" + String(tr(S_W_ASK_LINK)) + "\"><label for=l>";
  p += String(tr(S_W_CAL_LINK)) + " <small>" + tr(S_W_OPTIONAL) + "</small>" + (link ? "</summary>" : "</label>");
  p += "<input id=l name=c type=url pattern=\"https://script\\.google.*\" title=\"" + String(tr(S_W_LINK_START)) +
       "\" aria-label=\"" + tr(S_W_CAL_LINK) + "\" placeholder=\"" + (link ? tr(S_W_KEEP_LINK) : "https://script.google.com/…") +
       "\"><small>" + tr(S_W_LINK_HINT) + (link ? "</small></details>" : "</small></div>");
  p += "<button id=g data-n=\"" + String(tr(S_W_NEXT)) + "\">" + tr(S_W_CONNECT) + "</button><button id=k hidden>" +
       tr(S_W_SKIP) + "</button></form><small id=z>" + tr(S_W_FOOTER) + "</small></main>";
  p += FPSTR(STEPS);
  p += "</body></html>";
  return p;
}

static String cityPage() {
  String p = pageTop({PhoneScene::City}, heading(tr(S_CITY_ASK)), false);
  p += "<form method=post action=/save><label for=q>" + String(tr(S_CITY)) +
       "</label><input id=q name=q required minlength=2 maxlength=80 autocomplete=address-level2 aria-describedby=h>"
       "<small id=h>" + tr(S_CITY_HINT) + "</small><button id=g>" + tr(S_SEARCH) +
       "</button></form><small>Open-Meteo · GeoNames</small></main></body></html>";
  return p;
}

static String checkPage(PhoneScene scene, Str title, Str text) {
  String p = pageTop({scene}, heading(tr(title)) + "<p class=e>" + tr(text) + "</p>", true);
  p += "<a class=r href=/>" + String(tr(S_W_BACK)) + "</a></main></body></html>";
  return p;
}

// The hotspot closes after this one. The result appears on the badge.
static String sentPage(const char *words) {
  String p = pageTop({PhoneScene::Thanks}, heading(words), true);
  p += "<p>" + String(tr(S_W_RECONNECT)) + "</p></main></body></html>";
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
        server.page(400, checkPage(PhoneScene::City, S_W_CHECK, S_CITY_HINT));
        return;
      }
      *cityQuery = query;
      server.page(200, sentPage(tr(S_CITY_SENT)));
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
      server.page(400, checkPage(PhoneScene::Trouble, S_W_CHECK, S_W_CHECK_TEXT));
      return;
    }
    if (c.length() && !c.startsWith("https://script.google")) {
      server.page(400, checkPage(PhoneScene::Trouble, S_W_CHECK_LINK, S_W_LINK_START));
      return;
    }
    newSsid = s;
    newPass = p;
    if (c.length()) setCalendarUrl(c.c_str());
    char msg[400];
    snprintf(msg, sizeof msg, tr(S_W_TESTING), htmlEscape(s).c_str());
    server.page(200, sentPage(msg));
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
    problem = st.lastErr;
    return SetupResult::NotJoined;
  }
  chosen = problem = "";
  showConnected(newSsid.c_str());
  return SetupResult::Saved;
}

SetupResult runWifiSetup(SetupStart start) { return setupFromPhone(nullptr, start); }
SetupResult runCitySetup(String &query) { return setupFromPhone(&query, SetupStart::New); }
