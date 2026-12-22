// Exercise the real setup() from one wake to the next. The relay, radio,
// flash, buttons and peripherals are local stand-ins, never a live account.
#include "app.h"
#include "hardware.h"
#include "ota.h"
#include <Adafruit_GFX.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <cstddef>
#include <fstream>

void setup();
using sim::board;
using sim::Frame;
using sim::Press;

void loadNetworks() {}
int netCount() { return board.network < 0 ? 0 : 2; }
const WifiNet &netAt(int i) {
  static const WifiNet nets[] = {{"Home-test", "pw-test"}, {"Office-test", "pw-test"}};
  assert(i >= 0 && i < netCount());
  return nets[i];
}
void forgetNet(int) {}
const char *calendarUrl() { return "https://example.invalid/?t=test"; }
static Frame atWifiStart;
bool connectWifi() {
  assert(!board.hotspot);
  atWifiStart = board.panel;
  board.connections++;
  delay(board.networkDelay);
  if (board.network >= 0) {
    st.wifiCached = board.online;
    if (board.online) st.netIdx = board.network;
  }
  return board.online;
}
void wifiOff() {}
void addNet(const char *, const char *) { assert(false && "unexpected network change"); }
void setCalendarUrl(const char *) { assert(false && "unexpected calendar change"); }

constexpr uint32_t start = 1797858000;  // Monday 10:00 in UTC-3
constexpr int boot = PIN_BTN_BOOT, pwr = PIN_BTN_PWR, alarm = PIN_RTC_INT;
constexpr int reminderFrames = (2300 + 60) * 32, meetingFrames = (3460 + 60) * 32;
static const char *output;
static Lang sampleLanguage = LANG_PT;

static String meeting(int offset, uint32_t key = 3141592653u, int duration = 1800) {
  char json[200];
  const char *title = sampleLanguage == LANG_EN ? "Product review" : "Reunião de produto";
  snprintf(json, sizeof json, R"({"s":%u,"e":%u,"k":%u,"g":2,"t":"%s"})",
           start + offset, start + offset + duration, key, title);
  return json;
}

static void capture(const std::string &name, const Frame &frame) {
  if (!output) return;
  std::ofstream image(std::string(output) + "/" + name + ".pbm", std::ios::binary);
  image << "P4\n200 200\n";
  for (auto b : frame) image.put((char)~b);
  assert(image.good());
}

// Export the samples written by the real I2S playback loop as mono PCM.
static void captureSound(const std::string &name) {
  if (!output) return;
  const uint32_t bytes = board.samples.size() * 2;
  std::ofstream wav(std::string(output) + "/" + name + ".wav", std::ios::binary);
  auto le = [&](uint32_t value, int n) {
    for (int i = 0; i < n; i++) wav.put((char)(value >> (8 * i)));
  };
  wav << "RIFF"; le(bytes + 36, 4); wav << "WAVEfmt ";
  le(16, 4); le(1, 2); le(1, 2); le(32000, 4); le(64000, 4); le(2, 2); le(16, 2);
  wav << "data"; le(bytes, 4);
  for (auto sample : board.samples) le((uint16_t)sample, 2);
  assert(wav.good());
}

static void wake(uint32_t time, int pin = alarm, std::vector<Press> presses = {}) {
  board.epoch = time;
  board.ms = board.timer = 0;
  board.wakeSources = 0;
  board.wake = pin < 0 ? 0 : 1ULL << pin;
  board.presses = presses;
  board.frames.clear();
  board.scans.clear();
  board.netDrive.fill(0);
  board.holds.clear();
  board.fullRefreshes = 0;
  board.tones.clear();
  board.toneTimes.clear();
  cfg = Settings{};  // the firmware reloads NVS on every wake
  if (pin < 0) st = {};
  try {
    setup();
    assert(false && "setup did not enter deep sleep");
  } catch (const sim::Sleep &) {}
  assert(!board.fallingEdge);
  assert(board.wakeSources & (1ULL << boot));
  assert(board.wakeSources & (1ULL << pwr));
}

static void expectAlarm(uint32_t target) {
  assert(board.wakeSources & (1ULL << alarm));
  assert(board.timer > 0);
  const time_t epoch = target + 1;  // firmware arms the PCF85063 one second past a boundary
  const auto &t = *gmtime(&epoch);
  int reg = 0x0b;
  for (int v : {t.tm_sec, t.tm_min, t.tm_hour, t.tm_mday})
    assert(Wire.data[reg++] == (v / 10) * 16 + v % 10);
}

static void init(const String &events, int count = 2, int theme = THEME_PET) {
  board = {};
  sim::ota = {};
  board.events = events;
  cfg = Settings{};
  cfg.lang = sampleLanguage;
  cfg.theme = theme;
  cfg.syncMin = 0;
  cfg.reminders.count = count;
  clearChoices();
  saveSettings();
  wake(start - 1200, -1);
  assert(board.connections == 1 && st.lastSyncOk && st.n);
}

struct Buttons {
  std::vector<Press> presses{{pwr, 0}};
  uint32_t t = 1700;
  void down(int n = 1) {
    while (n-- > 0) { presses.push_back({pwr, t}); t += 500; }
  }
  void up() { presses.push_back({pwr, t, 700}); t += 1000; }
  void select() { presses.push_back({boot, t}); t += 500; }
  void back() { presses.push_back({boot, t, 700}); t += 1000; }
  void settings() { down(3); select(); }
  void tones() { settings(); down(3); select(); }
};

static bool lit(const Frame &f, int x, int y) {
  return f[25 * y + x / 8] & (128 >> (x % 8));
}

static void checkTurn(const std::string &title, int initial, int firstScan, bool reverse = false) {
  const bool still = cfg.menuEffect == MenuEffect::None;
  const std::string prefix = (still ? "still-" : cfg.menuEffect == MenuEffect::Spin ? "spin-" :
                              cfg.menuEffect == MenuEffect::Drop3D ? "drop3d-" : "") + title;
  const int direction = reverse ? -1 : 1;
  const int count = title == "main" ? 7 : 8;
  assert(board.holds.size() == (still ? 0 : firstScan + count + 1u));
  for (int i = 0; i < count; i++) {
    const Frame &from = board.frames.at(initial + i), &to = board.frames.at(initial + i + 1);
    const std::string name = prefix + "-" + std::to_string((count + direction * (i + 1)) % count);
    assert(from != to);
    if (!reverse) capture(name, to);
    if (still) continue;
    const size_t end = board.holds.at(firstScan + i);
    const size_t begin = i + firstScan ? board.holds.at(firstScan + i - 1) : 0;
    assert(end - begin == 13);  // six targets, seven settling scans, then HOLD
    for (size_t j = begin; j < end; j++) {
      const auto &pose = board.scans.at(j);
      assert(!memcmp(pose.data(), from.data(), 20 * 25));  // status bar never moves
      assert(!memcmp(&pose[190 * 25], &from[190 * 25], 10 * 25));  // nor the firmware version
      if (cfg.menuEffect == MenuEffect::Drop3D && j - begin == 2) {
        // Halfway through a short press the filled drop is coming from
        // above the outline. A long press must invert that order.
        int balance = 0;
        for (int y = 20; y < 181; ++y)
          for (int x = 0; x < 82; ++x)
            if (!lit(pose, x, y)) balance += y < 101 ? 1 : -1;
        assert(direction * balance > 0);
      }
      if (j - begin >= 5) assert(pose == to);
      else {
        assert(pose != to && pose != (j == begin ? from : board.scans.at(j - 1)));
        capture(name + (reverse ? "-prev-" : "-next-") + std::to_string(j - begin), pose);
      }
    }
  }
}

static void carousel(MenuEffect effect) {
  init("[" + meeting(0) + "]");
  cfg.menuEffect = effect;
  saveSettings();
  Buttons m;
  m.down(7); m.up(); m.select();  // wrap to Meetings, long PWR to Exit
  wake(start - 1100, pwr, m.presses);
  const int cleaning = effect == MenuEffect::Drop3D ? 2 : 0;
  assert(board.frames.size() == 10u + cleaning && board.fullRefreshes == 2);
  assert(board.frames[0] == board.frames[7] && board.frames[6] == board.frames[8]);
  checkTurn("main", 0, 0);
  Buttons s;
  s.settings(); s.down(8); s.up(); s.select(); s.back();
  wake(start - 1050, pwr, s.presses);
  assert(board.frames.size() == 16u + cleaning && board.fullRefreshes == 2);
  assert(board.frames[4] == board.frames[12] && board.frames[3] == board.frames[14]);
  checkTurn("settings", 4, 3);
  if (effect == MenuEffect::Spin || effect == MenuEffect::Drop3D) {
    Buttons rm, rs;
    rs.settings();
    for (int i = 0; i < 8; i++) { rm.up(); rs.up(); }
    rs.up();
    rm.back(); rs.back(); rs.back();
    wake(start - 1000, pwr, rm.presses);
    checkTurn("main", 0, 0, true);
    wake(start - 950, pwr, rs.presses);
    checkTurn("settings", 4, 3, true);
  }
  assert(board.connections == 1 && board.tones.empty());
}

static void checkDropExit() {
  const size_t end = board.frames.size();
  const auto &before = board.frames.at(end - 4);
  const auto &dark = board.frames.at(end - 3), &light = board.frames.at(end - 2);
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 200; ++x) {
      const bool inside = x < 87 && y >= 20 && y < 181;
      assert(lit(dark, x, y) == (inside ? false : lit(before, x, y)));
      assert(lit(light, x, y) == (inside ? true : lit(before, x, y)));
    }
}

static void dropGhosting() {
  init("[" + meeting(0) + "]");
  cfg.menuEffect = MenuEffect::Drop3D;
  saveSettings();
  const Frame sleeping = board.panel;
  for (int dir : {-1, 1}) {
    Buttons b;
    for (int i = 0; i < 14; ++i) dir < 0 ? b.up() : b.down();
    if (dir > 0) b.back();  // otherwise let the menu time out
    wake(start - 1100, pwr, b.presses);
    assert(board.holds.size() == 14 && board.frames[0] == board.frames[14]);
    for (int pulses : board.netDrive) assert(pulses == 0);
    checkDropExit();
    assert(board.panel == sleeping && board.fullRefreshes == 2);
  }
  // Interrupt the descent, then reverse it with a long PWR.
  board.scanMs = 30;
  wake(start - 980, pwr, {{pwr,0}, {pwr,1700}, {pwr,1910,750}, {boot,3500,700}});
  assert(board.holds.size() == 2 && board.holds[0] < 13);
  assert(board.frames[0] == board.frames[2]);
  for (int pulses : board.netDrive) assert(pulses == 0);
  checkDropExit();
  assert(board.panel == sleeping && board.connections == 1);
  puts("PASS  zero net short pulses on all 40000 pixels after two rotations and interrupted reverse, localized exit wash");
}

static void motionSettings() {
  init("[" + meeting(0) + "]");
  cfg.menuEffect = MenuEffect::Ink;
  saveSettings();
  Buttons b;
  b.settings(); b.down(4); b.select(); b.down(5); b.select();  // Ink drop -> 3D spin
  b.back(); b.back(); b.back();
  wake(start - 1100, pwr, b.presses);
  capture("motion-setting", board.frames.at(15));
  assert(cfg.menuEffect == MenuEffect::Spin);
  wake(start - 1000, pwr, b.presses);
  assert(cfg.menuEffect == MenuEffect::None);
  wake(start - 950, pwr, b.presses);
  capture("motion-3d", board.frames.at(15));
  assert(cfg.menuEffect == MenuEffect::Drop3D && board.holds.empty());
  wake(start - 900, pwr, b.presses);
  assert(cfg.menuEffect == MenuEffect::Ink && board.holds.size() == 7);
  checkDropExit();  // changing the effect must not skip the old column
  // A new tap during the fall must advance exactly one more position.
  board.scanMs = 30;
  wake(start - 800, pwr, {{pwr,0}, {pwr,1700}, {pwr,1910}, {boot,3000,700}});
  assert(board.frames.size() == 4 && board.holds.size() == 2);
  assert(board.holds[0] < 13 && board.holds[1] - board.holds[0] == 13);
  const auto afterTwo = board.frames[2];
  // A slow panel must not turn a quick tap into a long press.
  board.scanMs = 80;
  wake(start - 780, pwr, {{pwr,0}, {pwr,1700}, {pwr,1820}, {boot,4300,700}});
  assert(board.frames.size() == 4 && board.frames[2] == afterTwo);
  board.scanMs = 30;
  wake(start - 750, pwr, {{pwr,0}, {pwr,1700}, {pwr,1910,750}, {boot,3500,700}});
  assert(board.frames.size() == 4 && board.frames[0] == board.frames[2]);
  board.scanMs = 0;
  Buttons normal;
  normal.down(2); normal.back();
  wake(start - 700, pwr, normal.presses);
  assert(afterTwo == board.frames[2] && board.connections == 1);
  Buttons many;
  many.down(22); many.back();
  wake(start - 680, pwr, many.presses);
  assert(board.fullRefreshes == 3 && board.holds.size() == 21);
  assert(board.frames.size() == 24 && board.frames[1] == board.frames[22]);
  puts("PASS  effect selection, queued taps, long presses, slow display and cleanup between animations");
}

static void menuStart() {
  init("[" + meeting(0) + "]", 0);
  wake(start - 6, pwr, {{pwr,0}, {boot,14000,700}});
  assert(board.tones == std::vector<int>{meetingFrames});
  assert(board.toneTimes[0] >= start && board.toneTimes[0] < start + 2);
  wake(start + 15);
  assert(board.tones.empty() && board.connections == 1);
  puts("PASS  meeting start while the menu is open with reminders disabled, no duplicate on exit");
}

static void menuAndUpgrade() {
  init("[" + meeting(0) + "]", 0);
  // v1.1.0 stored just the first 13 bytes, through the theme.
  static_assert(offsetof(Settings, reminders) == 13);
  board.flash["cfg"].resize(13);
  wake(start - 1100);
  assert(!cfg.reminders.count && cfg.lang == sampleLanguage && cfg.theme == THEME_PET);
  expectAlarm(start);

  std::vector<Press> buttons = {{pwr, 0}};
  uint32_t t = 1700;
  auto down = [&]() { buttons.push_back({pwr, t}); t += 250; };
  auto select = [&]() { buttons.push_back({boot, t}); t += 250; };
  auto back = [&]() { buttons.push_back({boot, t, 700}); t += 900; };
  down(); down(); down(); select();  // Settings
  down(); down(); select();          // Reminders
  select(); select();                // Count = 2
  down(); select();                  // First reminder
  select(); down(); select();        // 10 -> 11 -> 10
  back(); back(); back(); back();
  wake(start - 1000, pwr, buttons);
  assert(cfg.reminders.count == 2 && cfg.reminders.minutes[0] == 10 && cfg.reminders.minutes[1] == 1);
  assert(st.nextSyncAt == UINT32_MAX && board.connections == 1);
  // The title returns to "10 min" while the cursor moves from +1 to -1.
  auto sameTitle = [&](int i, int j) {
    return memcmp(board.frames.at(i).data(), board.frames.at(j).data(), 20 * 25) == 0;
  };
  assert(!sameTitle(11, 12) && sameTitle(11, 14));
  capture("menu", board.frames.at(0));
  capture("ajustes", board.frames.at(4));
  capture("settings", board.frames.at(9));
  capture("editor", board.frames.at(11));
  expectAlarm(start - 600);
  wake(start - 605, pwr, {{pwr, 0}, {boot, 9000, 700}});  // still in the menu at 09:50
  assert(cfg.reminders.count == 2 && cfg.reminders.minutes[0] == 10 && cfg.reminders.minutes[1] == 1);
  assert(board.tones == std::vector<int>{reminderFrames} && board.connections == 1);
  expectAlarm(start - 540);
  puts("PASS  v1.1.0 settings, real button navigation, editing, saving and alert inside the menu");
}

// The actual width of the power readout varies by font, charge and cable.
// Its left edge is the first white pixel on the right half of a plain bar.
static void checkPower(const Frame &plain, const Frame &actual) {
  int left = 200;
  for (int y = 0; y < 20; y++)
    for (int x = 100; x < left; x++)
      if (lit(plain, x, y)) left = x;
  assert(left > 100 && left < 200);
  for (int y = 0; y < 20; y++)
    for (int x = left - 4; x < 200; x++)
      assert(lit(plain, x, y) == lit(actual, x, y));
}

static Frame header(const char *title) {
  Row blank{};
  epdOn();
  drawList(title, &blank, 1, 0, true);
  epdOff();
  return board.panel;
}

static void menuVersion() {
  // The actual top-level menus must show the running firmware even offline.
  init("[" + meeting(0) + "]");
  board.online = false;
  wake(start - 1100, pwr, {{pwr, 0}, {pwr, 1700}, {pwr, 2000}, {pwr, 2300}, {boot, 2600},
                          {boot, 3000, 700}, {boot, 4000, 700}});
  assert(board.connections == 1 && board.updates == 1);
  const auto menu = board.frames.at(0), settings = board.frames.at(4);
  GFXcanvas1 stamp(96, 10);
  U8G2_FOR_ADAFRUIT_GFX tiny;
  tiny.begin(stamp);
  tiny.setFont(u8g2_font_micro_tr);
  tiny.setFontMode(1);
  tiny.setForegroundColor(1);
  const auto tag = std::string("v") + fwVersion();
  tiny.drawUTF8(91 - tiny.getUTF8Width(tag.c_str()), 6, tag.c_str());
  auto checkFooter = [&](const Frame &frame) {
    int ink = 0;
    for (int y = 0; y < 10; y++)
      for (int x = 0; x < 96; x++) {
        const bool marked = !lit(frame, x + 104, y + 190);
        assert(marked == stamp.getPixel(x, y));
        if (marked) { assert(y >= 1 && y <= 5); ink++; }
      }
    assert(ink > 0);
  };
  for (Str id : {S_MENU, S_SETTINGS}) {
    const auto &actual = id == S_MENU ? menu : settings;
    const auto expected = header(tr(id));
    assert(!memcmp(actual.data(), expected.data(), 20 * 25));
    checkFooter(actual);
  }
  const MenuItem items[] = {{S_MEETINGS, "1/1"}, {S_SYNC_NOW}, {S_WIFI}, {S_SETTINGS},
                            {S_INFO}, {S_BATTERY, "100%"}, {S_EXIT}};
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    cfg.lang = lang;
    cfg.menuEffect = MenuEffect::Drop3D;
    for (auto mode : {BatteryDisplay::Both, BatteryDisplay::Percent, BatteryDisplay::Icon}) {
      cfg.batteryDisplay = mode;
      for (int pct : {-1, 5, 65, 100}) {
        uiCharging = pct < 0 || pct == 100;
        uiBattPct = pct;
        const auto power = header("");
        for (Str id : {S_MENU, S_SETTINGS}) {
          const auto plain = header(tr(id));
          epdOn();
          drawCarousel(id, items, 7, 1, true, 0);
          epdOff();
          assert(!memcmp(board.panel.data(), plain.data(), 500));
          checkPower(power, board.panel);
          checkFooter(board.panel);
          if (mode == BatteryDisplay::Both && (pct == 100 || (lang == LANG_PT && pct < 0)))
            capture(std::string(id == S_MENU ? "menu-" : "ajustes-") + std::to_string(lang) +
                    "-" + std::to_string(pct), board.panel);
        }
      }
    }
  }
  puts("PASS  five-pixel version in both footers, six languages, three power layouts, charging and USB");
}

static void batterySettings() {
  init("[" + meeting(0) + "]");
  static_assert(offsetof(Settings, batteryDisplay) == 24);  // v1.4.0
  cfg.menuEffect = MenuEffect::Spin;
  saveSettings();
  auto &saved = board.flash.at("cfg");
  saved.resize(24);
  wake(start - 1180);
  assert(cfg.batteryDisplay == BatteryDisplay::Both && cfg.menuEffect == MenuEffect::Spin);
  assert(cfg.lang == sampleLanguage && cfg.reminders.count == 2);
  cfg.menuEffect = MenuEffect::Drop3D;
  saveSettings();
  saved.at(24) = 255;
  wake(start - 1160);
  assert(cfg.batteryDisplay == BatteryDisplay::Both && cfg.menuEffect == MenuEffect::Drop3D);
  const auto original = board.panel;
  Buttons b;
  b.settings(); b.down(4); b.select(); b.down(6); b.select();
  b.back(); b.back(); b.back();
  uint32_t now = start - 1100;
  for (auto mode : {BatteryDisplay::Percent, BatteryDisplay::Icon, BatteryDisplay::Both}) {
    const auto last = board.panel;
    const uint32_t oldHash = st.shownHash;
    wake(now, pwr, b.presses);
    assert(cfg.batteryDisplay == mode && saved.at(24) == (uint8_t)mode);
    assert(board.panel != last && oldHash != st.shownHash);
    assert(!memcmp(&last[500], &board.panel[500], 4500));
    // The row changes immediately, as does the bar above it.
    const auto &selected = board.frames.at(16);
    assert(memcmp(board.frames.at(15).data(), selected.data(), 500));
    checkPower(board.panel, selected);
    assert(board.connections == 1);
    const auto suffix = std::to_string((int)mode);
    capture("battery-" + suffix, selected);
    capture("battery-menu-" + suffix, board.frames.at(18));
    capture("battery-settings-" + suffix, board.frames.at(17));
    capture("battery-sleep-" + suffix, board.panel);
    bool outline = true;
    for (int x = 168; x < 190; ++x) outline &= lit(board.panel, x, 5) && lit(board.panel, x, 15);
    assert(outline == (mode != BatteryDisplay::Percent));
    if (mode == BatteryDisplay::Icon)
      for (int y = 0; y < 20; ++y)
        for (int x = 100; x < 168; ++x) assert(!lit(board.panel, x, y));
    wake(now + 15);
    assert(cfg.batteryDisplay == mode && board.frames.empty());
    now += 80;
  }
  assert(board.panel == original);
  uiCharging = true;
  uiBattPct = -1;
  const auto usb = header("");
  for (auto mode : {BatteryDisplay::Percent, BatteryDisplay::Icon, BatteryDisplay::Both}) {
    cfg.batteryDisplay = mode;
    uiBattPct = -1;
    assert(usb == header(""));
    uiBattPct = 100;
    const auto full = header("");
    uiBattPct = 5;
    const auto low = header("");
    assert(low != full && full != usb);
    if (mode != BatteryDisplay::Percent) {
      for (int x = 170; x < 188; x++) {
        assert(lit(full, x, 10));
        assert(lit(low, x, 10) == (x == 170));
      }
    }
  }
  puts("PASS  battery selection, v1.4.0 migration, invalid data, save, reboot, 5%, 100% and USB");
}

static void bootFeedback() {
  for (auto mode : {BatteryDisplay::Both, BatteryDisplay::Percent, BatteryDisplay::Icon}) {
    init("[" + meeting(0) + "]");
    cfg.menuEffect = MenuEffect::Drop3D;
    cfg.batteryDisplay = mode;
    saveSettings();
    const auto suffix = std::to_string((int)mode);
    for (bool reminder : {false, true}) {
      const uint32_t now = start - (reminder ? 599 : 1100);
      wake(now);
      const auto sleeping = board.panel;
      const auto name = (reminder ? "boot-countdown-" : "boot-") + suffix;
      capture(name, sleeping);
      board.networkDelay = 5200;
      const int before = board.connections;
      wake(now + 10, boot, {{boot, 0}});
      assert(!uiSyncing && board.connections == before + 1 && board.tones.empty());
      assert(board.fullRefreshes == 0 && board.holds == std::vector<size_t>{13});
      assert(board.frames.size() == 2 && atWifiStart == board.frames.front());
      assert(board.panel == sleeping && atWifiStart != sleeping);
      for (int i = 0; i < 13; ++i) {
        const auto &frame = board.scans.at(i);
        assert(!memcmp(&frame[500], &sleeping[500], 4500));
        if (reminder) {
          for (int y = 0; y < 20; y++)
            assert(!memcmp(&frame[25 * y + 3], &sleeping[25 * y + 3], 22));
        } else checkPower(sleeping, frame);
        if (i < 6) {
          assert(frame != (i ? board.scans.at(i - 1) : sleeping));
          capture(name + "-" + std::to_string(i), frame);
        }
        if (i >= 5) assert(frame == atWifiStart);
      }
    }
    board.online = false;
    const auto last = board.panel;
    wake(start - 570, boot, {{boot, 0}});
    assert(st.fails == 1 && board.panel == last && board.holds.size() == 1);
    assert(!uiSyncing && atWifiStart != last);
  }
  init("[" + meeting(0) + "]");
  const auto sleeping = board.panel;
  wake(start - 1150, boot, {{boot, 0}});
  assert(cfg.menuEffect == MenuEffect::None && board.holds.empty() && board.fullRefreshes == 0);
  assert(board.frames.size() == 3 && board.frames.at(1) == atWifiStart && board.panel == sleeping);
  assert(board.frames.front() != sleeping && board.frames.front() != atWifiStart);
  cfg.menuEffect = MenuEffect::Ink;
  saveSettings();
  board.usb = true;  // change the bar so the retained image cannot be reconstructed
  wake(start - 1100, boot, {{boot, 0}});
  assert(board.fullRefreshes == 1 && board.holds == std::vector<size_t>{12});
  assert(board.frames.size() == 3 && board.frames.at(1) == atWifiStart && !uiSyncing);
  st.nextSyncAt = start - 590;
  wake(start - 590);
  assert(board.holds.empty() && board.tones == std::vector<int>{reminderFrames});
  wake(start + 1);
  wake(start + 90, boot, {{boot, 0}, {pwr, 1000}, {boot, 1500}});
  assert(board.frames.size() == 3 && board.holds.empty());  // confirmation, then cancel
  wake(start + 110, boot, {{boot, 0, 1400}});
  assert(board.holds.empty() && board.ms >= MAINTENANCE_S * 1000);
  puts("PASS  BOOT drop before Wi-Fi, slow/failed sync, countdown, still mode and other wake paths");
}

static void powerDuringSync() {
  init("[" + meeting(0) + "]");
  cfg.menuEffect = MenuEffect::Drop3D;
  saveSettings();
  const auto sleeping = board.panel;
  board.scanMs = 25;
  board.networkDelay = 1000;
  for (uint32_t press : {240u, 900u}) {  // during the drop, then during Wi-Fi
    wake(start - 1100 + press / 10, boot, {{boot, 0}, {pwr, press}, {boot, 2200, 700}});
    assert(board.frames.size() == 5 && board.holds.size() == 1);
    checkDropExit();
    assert(board.frames[0] == atWifiStart && board.frames[1] != sleeping && board.panel == sleeping);
    assert(board.fullRefreshes == 2 && board.ms < 4000);
  }
  // PWR consumed by a reminder must not open the menu after sync.
  wake(start - 598, boot, {{boot, 0}, {pwr, 950}});
  assert(board.tones.size() == 1 && board.tones[0] < reminderFrames);
  assert(board.ms < 4000 && board.fullRefreshes == 0 && board.connections == 4);
  puts("PASS  PWR during BOOT animation and Wi-Fi opens the menu, silencing an alert does not");
}

static void reminders() {
  init("[" + meeting(0) + "]");
  expectAlarm(start - 600);
  board.online = false;
  auto free = board.panel;
  wake(start - 599);
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(start - 540);
  auto early = board.panel;
  capture("ten-minutes", early);
  wake(start - 595);
  assert(board.tones.empty() && board.frames.empty());
  for (uint32_t mins = 9; mins > 1; mins--) {
    const auto before = board.panel;
    wake(start - mins * 60 + 1);
    assert(board.tones.empty() && board.frames.size() == 1 && board.panel != before && !board.fullRefreshes);
    assert(!memcmp(&board.panel[500], &before[500], 4500));
    expectAlarm(start - (mins - 1) * 60);
    capture("minute-" + std::to_string(mins), board.panel);
  }
  wake(start - 59);
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(start);
  capture("one-minute", board.panel);
  assert(free != early && early != board.panel);
  // Reminder steps change the top 20 rows only.
  for (size_t i = 500; i < free.size(); i++)
    assert(free[i] == early[i] && early[i] == board.panel[i]);
  wake(start + 1);
  assert(board.tones == std::vector<int>{meetingFrames});
  expectAlarm(start + 1800);
  wake(start + 15);
  assert(board.tones.empty() && board.connections == 1);
  puts("PASS  09:50 and 09:59 reminders, 10:00 start, no duplicates or extra Wi-Fi");
}

static void countdownOptions() {
  init("[" + meeting(0) + "]", MAX_REMINDERS);
  Buttons b;
  b.settings(); b.down(2); b.select();
  b.up(); b.up(); b.select();  // scroll to the last setting, turn off countdown
  b.up(); b.select();          // turn off reminder sound
  b.back(); b.back(); b.back();
  wake(start - 1070, pwr, b.presses);
  assert(!cfg.countdown && !cfg.reminders.sound && cfg.reminders.count == 5);
  capture("five-reminders", board.frames.at(7));
  capture("countdown-off-list", board.frames.at(10));
  expectAlarm(start - 900);
  wake(start - 899);
  assert(board.tones.empty() && board.frames.size() == 1 && !cfg.countdown);
  expectAlarm(start - 600);
  capture("steps", board.panel);
  wake(start - 839);
  assert(board.frames.empty() && board.tones.empty() && board.connections == 1);
  expectAlarm(start - 600);
  cfg.reminders.sound = true;
  saveSettings();
  wake(start - 599);
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(start - 300);
  puts("PASS  all five reminders, scrolling, silent step display and no minute wakes when disabled");
}

static void reminderBar() {
  init("[" + meeting(0) + "]", 1);
  cfg.reminders.minutes[0] = 60;
  const struct { BatteryDisplay mode; int pct; } power[] = {
    {BatteryDisplay::Both, -1}, {BatteryDisplay::Both, 100},
    {BatteryDisplay::Percent, 100}, {BatteryDisplay::Icon, 100}
  };
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    cfg.lang = lang;
    for (auto [mode, pct] : power) {
      cfg.batteryDisplay = mode;
      uiCharging = true;
      uiBattPct = pct;
      for (int theme = 0; theme < THEME_COUNT; theme++) {
        cfg.theme = theme;
        View v{Screen::Free};
        v.now = start - 3600;
        v.next = &st.ev[0];
        v.battPct = pct;
        render(v);
        const auto normal = board.panel;
        uiSyncing = true;
        render(v);
        uiSyncing = false;
        checkPower(normal, board.panel);
        if (theme == THEME_PET && mode == BatteryDisplay::Both && pct == 100)
          capture("sync-" + std::to_string(lang), board.panel);
        v.reminders.consider(cfg.reminders, v.now, start);
        render(v);
        const auto reminder = board.panel;
        assert(normal != reminder && !memcmp(&normal[500], &reminder[500], 4500));
        if (theme == THEME_PET && mode == BatteryDisplay::Both)
          capture("bar-" + std::to_string(lang) + "-" + std::to_string(pct), reminder);
        uiSyncing = true;
        render(v);
        uiSyncing = false;
        assert(board.panel != reminder);
        // Sync arrows replace only the bell. Power and the rest of the
        // countdown stay in place, even when the charging bolt is present.
        checkPower(normal, reminder);
        for (int y = 0; y < 20; y++)
          assert(!memcmp(&board.panel[25 * y + 3], &reminder[25 * y + 3], 22));
      }
    }
  }
  puts("PASS  60-minute badge across six languages, three themes, charging, USB and sync");
}

static void tones() {
  init("[" + meeting(0) + "]");
  static_assert(offsetof(Settings, reminderTone) == 20);
  cfg.chime = cfg.reminders.sound = false;
  saveSettings();
  board.flash["cfg"].resize(20);  // v1.3.0
  wake(start - 1100);
  assert(!cfg.chime && !cfg.reminders.sound && cfg.reminders.count == 2);
  assert(cfg.menuEffect == MenuEffect::None && cfg.countdown);
  assert(cfg.meetingTone == Ringtone::Call && cfg.reminderTone == Ringtone::Drops);
  wake(start - 599);
  assert(board.tones.empty());
  for (auto kind : {Chime::Reminder, Chime::Meeting}) {
    for (int i = 0; i < (int)Ringtone::Count; i++) {
      const auto tone = (Ringtone)i;
      cfg.meetingTone = cfg.reminderTone = tone;
      playChime(kind);
      assert(board.samples.size() == (chimeDurationMs(kind, tone) + 60) * 32);
      int peak = 0;
      for (int sample : board.samples) peak = max(peak, abs(sample));
      assert(peak > 8000 && peak < 20000);
      assert(board.samples.front() == 0 && board.samples.back() == 0);
      captureSound(std::string(kind == Chime::Reminder ? "reminder-" : "start-") + std::to_string(i));
    }
  }

  init("[" + meeting(0) + "]");
  Buttons b;
  b.tones();
  b.select(); b.down(2); b.select();   // Lembretes > Pulso
  b.t += 5600;
  b.back(); b.down(); b.select();      // Início
  b.down(2); b.select(); b.t += 1400;  // Curto
  b.back(); b.back(); b.back(); b.back();
  wake(start - 1070, pwr, b.presses);
  assert((board.tones == std::vector<int>{5460 * 32, 1210 * 32}));
  capture("ringtones", board.frames.at(8));
  capture("reminder-picker", board.frames.at(9));
  capture("pulse", board.frames.at(12));
  capture("start-picker", board.frames.at(15));
  wake(start - 599);
  assert(cfg.reminderTone == Ringtone::Pulse && cfg.meetingTone == Ringtone::Short);
  assert(board.tones == std::vector<int>{5460 * 32});
  wake(start - 59, alarm, {{pwr, 600}});
  assert(board.tones.size() == 1 && board.tones[0] > 0 && board.tones[0] < 32000);
  assert(board.ms >= 680 && board.ms < 1000 && board.connections == 1);
  wake(start + 1);
  assert(board.tones == std::vector<int>{1210 * 32});
  puts("PASS  v1.3.0 mute migration, tone picker, audible PCM, interruption and independent saved sounds");
}

static void previewControls(Chime kind) {
  const bool reminder = kind == Chime::Reminder;
  const int initial = (int)(reminder ? Ringtone::Drops : Ringtone::Call);
  for (int i = 0; i <= (int)Ringtone::Count; i++) {
    init("[" + meeting(0) + "]");
    Buttons b;
    b.tones();
    if (!reminder) b.down();
    b.select();
    if (i < initial) b.up();
    else b.down(i - initial);
    b.select();
    // Stop each preview with PWR or BOOT. Its button must not also move
    // the cursor or replay the just-selected tone.
    const bool silent = i == (int)Ringtone::Count;
    if (!silent) b.presses.push_back({i % 2 ? pwr : boot, b.t - 100});
    b.back(); b.back(); b.back(); b.back();
    wake(start - 1080, pwr, b.presses);
    // Replaying the tone already checked by default needs no panel refresh.
    const size_t selected = (reminder ? 9 : 10) + abs(i - initial) + (i != initial);
    assert(board.frames.size() == selected + 5);
    if (reminder) assert(cfg.chime && cfg.meetingTone == Ringtone::Call);
    else assert(cfg.reminders.sound && cfg.reminderTone == Ringtone::Drops);
    assert(silent ? board.tones.empty() : board.tones.size() == 1 && board.tones[0] < 16000);
    capture(std::string(reminder ? "choice-" : "start-choice-") + std::to_string(i), board.frames.at(selected));
    wake(reminder ? start - 599 : start + 1);
    assert((reminder ? cfg.reminders.sound : cfg.chime) == !silent);
    if (silent) assert(board.tones.empty());
    else {
      assert((reminder ? cfg.reminderTone : cfg.meetingTone) == (Ringtone)i);
      assert(board.tones.size() == 1 && board.tones[0] == (int)(chimeDurationMs(kind, (Ringtone)i) + 60) * 32);
    }
  }
}

static void earlyFinish() {
  init("[" + meeting(0) + "," + meeting(5400) + "]");
  wake(start + 1);
  auto busy = board.panel;
  capture("busy", busy);
  const auto choices = board.flash["choices"];
  const auto settings = board.flash["cfg"];
  board.online = false;
  wake(start + 300, boot, {{boot, 0}});
  assert(board.ms >= 10000 && board.frames.size() == 2 && board.panel == busy);
  const auto prompt = board.frames[0];
  assert(prompt != busy && !board.flash.count("ended"));
  capture("confirm", prompt);
  wake(start + 320, boot, {{boot, 0}, {pwr, 1200}, {boot, 1700}});
  assert(board.ms < 2000 && board.panel == busy && !board.flash.count("ended"));
  assert(board.frames.size() == 3 && board.frames.front() == prompt);
  const auto cancel = board.frames.at(1);
  capture("cancel", cancel);
  assert(!memcmp(prompt.data(), cancel.data(), 120 * 25));
  assert(!lit(prompt, 164, 138) && lit(prompt, 164, 173));
  assert(lit(cancel, 164, 138) && !lit(cancel, 164, 173));
  wake(start + 330, boot, {{boot, 0}, {boot, 1200, 750}});
  assert(board.panel == busy && !board.flash.count("ended"));
  wake(start + 360, boot, {{boot, 0}, {boot, 1200}});
  assert(board.frames.front() == prompt && board.panel != busy && board.panel != prompt);
  assert(board.connections == 1 && board.tones.empty() && st.n == 1 && st.ev[0].s == start + 5400);
  assert(board.flash["choices"] == choices && board.flash["cfg"] == settings);
  expectAlarm(start + 4800);
  const auto available = board.panel;
  capture("available", available);

  board.online = true;
  wake(start + 400, boot, {{boot, 0}});  // outside a meeting, BOOT still syncs
  assert(board.connections == 2 && board.panel == available && st.n == 1);
  wake(start + 420, -1);  // cold reboot and fresh calendar, same occurrence still returned
  assert(st.n == 1 && board.panel == available);
  wake(start + 4801);
  assert(board.tones == std::vector<int>{reminderFrames});
  wake(start + 5401);
  assert(board.tones == std::vector<int>{meetingFrames});
  puts("PASS  timeout, cancel, long second press, confirm, re-sync, restart and next occurrence");
}

static void petMoods() {
  init("[" + meeting(-3600, 11) + "," + meeting(-1800, 12) + "," + meeting(0, 13) + "]");
  wake(start + 1);
  const Frame tired = board.panel;
  capture("tired", tired);
  wake(start + 4 * 86400);  // Christmas
  const Frame holiday = board.panel;
  capture("christmas", holiday);
  wake(start + 18 * 86400 + 7 * 3600);  // Friday at 17:00
  const Frame friday = board.panel;
  capture("friday", friday);
  board.adc = 1780;
  wake(start + 19 * 86400);
  capture("hungry", board.panel);
  assert(tired != holiday && holiday != friday && friday != board.panel && board.connections == 1);
  puts("PASS  back-to-back meetings, holidays, Friday afternoons and battery priority");
}

static void weatherScenes() {
  using namespace weather;
  init("[" + meeting(0) + "]");
  cfg.weatherEnabled = true;
  View v{Screen::Free};
  v.battPct = 65;
  v.now = start - 1200;
  Event next = st.ev[0];
  v.next = &next;
  std::vector<Frame> art;
  for (int p = 0; p < 3; ++p) {
    next.s = start + (p == 2 ? 24 : p == 1 ? 5 : 0) * 3600;
    next.e = next.s + 1800;
    v.now = p == 2 ? start + 11 * 3600 : next.s - 1200;
    v.period = (Period)p;
    v.mood = p == 2 ? Mood::Sleep : Mood::Normal;
    v.conditions = {};
    render(v);
    const Frame plain = board.panel;
    for (int k = 1; k < (int)Sky::Count; ++k) {
      static constexpr int temps[] = {0, 25, 23, 19, 13, 16, 18, 21, -3, 15};
      v.conditions = {(Sky)k, (int8_t)(temps[k] + (p == 1 ? 3 : p == 2 ? -4 : 0)), (uint8_t)(p != 2)};
      render(v);
      assert(!memcmp(board.panel.data(), plain.data(), 500));
      assert(!memcmp(&board.panel[145 * 25], &plain[145 * 25], 55 * 25));
      capture("weather-" + std::to_string(p) + "-" + std::to_string(k), board.panel);
      Frame picture = board.panel;
      // Every combination must be distinguishable without relying on
      // the temperature, label or speech bubble.
      for (int y = 0; y < 145; ++y)
        memset(&picture[25 * y], 0, y < 68 ? 13 : 7);
      for (const auto &other : art) assert(picture != other);
      art.push_back(picture);
    }
  }
  assert(art.size() == 27);
  v.next = &st.ev[0];
  v.now = start - 1200;
  for (auto m : {Mood::Focus, Mood::Tired, Mood::Sick, Mood::Hungry, Mood::Eating,
                 Mood::Holiday, Mood::Party, Mood::Happy}) {
    v.mood = m;
    v.holiday.costume = m == Mood::Holiday ? C_FLAG : C_NONE;
    v.period = Period::Morning;
    v.conditions = {};
    render(v);
    const Frame special = board.panel;
    v.conditions = {Sky::Rain, 18, 1};
    render(v);
    if (m != Mood::Happy) {
      for (int y = 20; y < 145; ++y)
        assert(!memcmp(&board.panel[25 * y + 8], &special[25 * y + 8], 17));
    }
    capture("weather-mood-" + std::to_string((int)m), board.panel);
  }
  v.mood = Mood::Normal;
  v.now = start - 599;
  v.reminders.consider(cfg.reminders, v.now, start);
  render(v);
  capture("weather-reminder", board.panel);
  const Frame active = board.panel;
  v.reminders = {};
  render(v);
  assert(!memcmp(&active[500], &board.panel[500], 4500));
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    cfg.lang = lang;
    for (auto t : {THEME_PET, THEME_DOOR, THEME_CLASSIC}) {
      cfg.theme = t;
      uiCharging = true;
      v.battPct = 100;
      v.conditions = {Sky::Storm, -10, 1};
      render(v);
      const Frame storm = board.panel;
      capture("weather-lang-" + std::to_string(lang) + "-" + std::to_string(t), storm);
      v.conditions = {};
      render(v);
      checkPower(board.panel, storm);
      if (t != THEME_PET) assert(!memcmp(&storm[500], &board.panel[500], 4500));
    }
  }
  uiCharging = false;
  puts("PASS  27 distinct weather scenes, all six languages, special moods, reminders and three themes");
}

static void endMenu() {
  init("[" + meeting(0) + "]");
  cfg.menuEffect = MenuEffect::Drop3D;
  saveSettings();
  wake(start + 1);
  const auto busy = board.panel;
  wake(start + 240, boot, {{boot, 0}, {pwr, 8600}});
  assert(board.ms >= 10000 && board.ms < 11000 && board.panel == busy);
  assert(board.frames.size() == 3 && board.fullRefreshes == 0);
  const auto ok = board.frames.front(), cancel = board.frames[1];
  wake(start + 270, boot, {{boot, 0}, {pwr, 700, 750}, {boot, 1900}});
  assert(board.panel == busy && board.frames[1] == cancel && !board.flash.count("ended"));
  // BOOT while the e-paper panel is updating the selection still cancels.
  board.scanMs = 160;
  wake(start + 300, boot, {{boot, 0}, {pwr, 1100}, {boot, 1320}});
  assert(board.ms < 4000 && board.panel == busy && !board.flash.count("ended"));
  board.scanMs = 0;
  wake(start + 330, boot, {{boot, 0}, {pwr, 800}, {pwr, 1500}, {boot, 2300}});
  assert(board.frames.size() == 4 && board.frames[0] == ok && board.frames[1] == cancel);
  assert(board.frames[2] == ok && board.panel != busy && board.flash.count("ended"));
  assert(board.connections == 1 && !st.n && board.tones.empty());
  puts("PASS  end menu defaults to OK, PWR wraps both ways, BOOT selects during refresh, fixed timeout");
}

static void overlapping() {
  init("[" + meeting(0) + "," + meeting(300, 62) + "]");
  wake(start + 401);
  const auto busy = board.panel;
  wake(start + 450, boot, {{boot, 0}, {boot, 1200}});
  assert(st.n == 1 && st.ev[0].k == 62 && board.panel != busy);
  expectAlarm(start + 2100);
  const auto stillBusy = board.panel;
  wake(start + 480, boot, {{boot, 0}, {boot, 1200}});
  assert(!st.n && board.panel != stillBusy);
  wake(start + 500, -1);
  assert(!st.n);  // both still on the relay
  board.events = "[" + meeting(0, 110) + "," + meeting(600) + "]";
  wake(start + 520, boot, {{boot, 0}});
  assert(st.n == 2);  // same start with a new key, same key with a new start
  expectAlarm(start + 540);

  init("[" + meeting(0) + "," + meeting(1800, 62) + "]");
  wake(start + 1741);  // the second meeting's one-minute reminder
  assert(board.tones == std::vector<int>{reminderFrames});
  wake(start + 1798, boot, {{boot, 0}, {pwr, 550}, {pwr, 1150}, {boot, 1900, 200}});
  assert(st.n == 2 && !board.flash.count("ended"));
  assert(board.tones == std::vector<int>{meetingFrames});
  expectAlarm(start + 3600);
  puts("PASS  overlapping meetings, rescheduling and a confirmation across a meeting boundary");
}

static void fullHistory() {
  init("[" + meeting(0) + "]", 0, THEME_CLASSIC);
  for (int i = 0; i < MAX_EVENTS + 2; i++) {
    const int offset = i * 1800;
    board.events = "[" + meeting(offset) + "]";
    wake(start + offset + 1, -1);
    assert(st.n == 1);
    wake(start + offset + 300, boot, {{boot, 0}, {boot, 1200}});
    assert(!st.n);
  }
  assert(board.flash.at("ended").size() == MAX_EVENTS * 2 * sizeof(uint32_t));
  wake(start + (MAX_EVENTS + 1) * 1800 + 400, -1);
  assert(!st.n);
  puts("PASS  bounded history and repeated early finishes in the same series");
}

static void syncAndSound() {
  init("[" + meeting(0) + "]");
  st.nextSyncAt = start - 605;
  board.online = false;
  board.networkDelay = 15000;
  wake(start - 605);
  assert(st.fails && board.tones == std::vector<int>{reminderFrames});
  expectAlarm(start - 540);
  cfg.reminders.sound = false;
  saveSettings();
  const auto early = board.panel;
  wake(start - 59);
  assert(board.tones.empty() && early != board.panel);
  wake(start + 1);
  assert(board.tones == std::vector<int>{meetingFrames});

  init("[" + meeting(0) + "]");
  setChoice(st.ev[0].k, false);
  saveSettings();
  wake(start - 599);
  assert(board.tones.empty());
  wake(start + 1, boot, {{boot, 0}});
  assert(board.tones.empty() && board.connections == 2 && board.ms < 2000);

  init("[" + meeting(0) + "]");
  st.lastUpdateCheck = 0;
  board.updates = 0;
  wake(start - 630, boot, {{boot, 0}});
  wake(start - 59, boot, {{boot, 0}});
  assert(board.updates == 0 && board.tones == std::vector<int>{reminderFrames});
  puts("PASS  failed sync, silent reminders, ignored meetings and postponing automatic updates");
}

static void privacyAndControls() {
  init("[" + meeting(0) + "]");
  for (uint8_t lang = 0; lang < LANG_COUNT; lang++) {
    cfg.lang = lang;
    saveSettings();
    wake(start + 300 + 10 * lang, boot, {{boot, 0}, {pwr, 1100}, {boot, 1700}});
    assert(board.frames.size() == 3 && st.n == 1);
    capture("confirm-" + std::to_string(lang), board.frames.front());
    capture("cancel-" + std::to_string(lang), board.frames.at(1));
  }
  cfg.lang = LANG_PT;
  cfg.showTitles = false;
  saveSettings();
  wake(start + 370, boot, {{boot, 0}, {pwr, 1100}, {boot, 1700}});
  const auto hidden = board.frames.front();
  capture("private", hidden);
  cfg.showTitles = true;
  cfg.theme = THEME_DOOR;
  saveSettings();
  strcpy(st.ev[0].t, "Private");
  wake(start + 380, boot, {{boot, 0}, {pwr, 1100}, {boot, 1700}});
  assert(board.frames.front() == hidden);
  wake(start + 390, boot, {{boot, 0, 1400}});
  assert(board.ms >= MAINTENANCE_S * 1000 && st.n == 1 && !board.flash.count("ended"));
  board.adc = 1600;
  wake(start + 490, boot, {{boot, 0}, {boot, 1200}});
  assert(!(board.wakeSources & (1ULL << alarm)) && !board.flash.count("ended"));
  puts("PASS  all six languages, hidden titles, door sign, held BOOT and critical battery");
}

static void otaRename() {
  using sim::ota;
  const String old = "https://github.com/raphaelbs/meeting-badge/releases/";
  const String current = "https://github.com/raphaelbs/tintinha/releases/";
  char version[16] = "";
  board = {};
  ota = {};
  ota.replies[current + "latest"] = {404, ""};
  ota.replies[old + "latest"] = {302, old + "tag/v1.2.1"};
  assert(otaLatest(version, sizeof version) && strcmp(version, "1.2.1") == 0);
  assert((ota.requests == std::vector<String>{current + "latest", old + "latest"}));
  ota.complete = false;
  assert(!otaInstall(version, nullptr));
  assert(ota.download == old + "download/v1.2.1/firmware.bin" && !board.flash.count("pending"));

  ota = {};
  ota.replies[current + "latest"] = {302, current + "tag/v9.8.7"};
  assert(otaLatest(version, sizeof version) && strcmp(version, "9.8.7") == 0);
  assert(ota.requests == std::vector<String>{current + "latest"});
  assert(!otaIsNewer(fwVersion()));
  try {
    otaInstall(version, nullptr);
    assert(false && "a successful OTA should restart");
  } catch (const sim::Restart &) {}
  assert(ota.download == current + "download/v9.8.7/firmware.bin" && board.flash.count("pending"));
  otaBootCheck();  // still running the previous version after reboot
  assert(!board.flash.count("pending") && otaIsBad(version));

  // Do not use a stale tag or fall back to another source on transport errors.
  for (int status : {0, 301, 503}) {
    ota = {};
    ota.replies[current + "latest"] = {status, current + "latest"};
    assert(!otaLatest(version, sizeof version) && ota.requests.size() == 1);
  }
  puts("PASS  OTA before and after the rename, failed downloads and rollback detection");
}

static void menuUpdate() {
  init("[" + meeting(0) + "]");
  const String base = "https://github.com/raphaelbs/tintinha/releases/";
  sim::ota.replies[base + "latest"] = {302, base + "tag/v9.8.7"};
  Buttons b;
  b.settings(); b.down(5); b.select();  // Updates
  b.down(); b.select(); b.select();     // Check now, Install
  try {
    wake(start - 1050, pwr, b.presses);
    assert(false && "install did not restart");
  } catch (const sim::Restart &) {}
  assert(sim::ota.download == base + "download/v9.8.7/firmware.bin");
  assert(board.flash.count("pending") && board.connections == 2);
  puts("PASS  actual buttons through Settings, Updates, Check now and Install to a simulated OTA restart");
}

#include "weather_cases.h"

int main(int argc, char **argv) {
  output = argc > 1 ? argv[1] : nullptr;
  if (argc > 2 && !strcmp(argv[2], "en")) sampleLanguage = LANG_EN;
  for (auto effect : {MenuEffect::Ink, MenuEffect::Spin, MenuEffect::None, MenuEffect::Drop3D}) carousel(effect);
  puts("PASS  both carousels, wraparound, ink drop, 3D spin, vertical 3D drop, still mode, pixel pulses and HOLD");
  dropGhosting();
  motionSettings();
  menuStart();
  menuAndUpgrade();
  menuVersion();
  batterySettings();
  bootFeedback();
  powerDuringSync();
  reminders();
  countdownOptions();
  reminderBar();
  tones();
  previewControls(Chime::Reminder);
  previewControls(Chime::Meeting);
  puts("PASS  silent scrolling, preview stop with either button, saved ringtone and mute for both alerts");
  earlyFinish();
  endMenu();
  petMoods();
  weatherScenes();
  weatherTest::schedule();
  weatherTest::locations();
  weatherTest::cancelPortal();
  weatherTest::outages();
  overlapping();
  fullHistory();
  syncAndSound();
  privacyAndControls();
  otaRename();
  menuUpdate();
  return 0;
}
