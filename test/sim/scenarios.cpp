// Exercise the real setup() from one wake to the next. The relay, radio,
// flash, buttons and peripherals are local stand-ins, never a live account.
#include "app.h"
#include "hardware.h"
#include "ota.h"
#include <cstddef>
#include <fstream>

void setup();
using sim::board;
using sim::Frame;
using sim::Press;

void loadNetworks() {}
int netCount() { return 0; }
const WifiNet &netAt(int) { static WifiNet net{}; return net; }
void forgetNet(int) {}
const char *calendarUrl() { return "https://example.invalid/?t=test"; }
bool connectWifi() {
  board.connections++;
  delay(board.networkDelay);
  return board.online;
}
void wifiOff() {}
SetupResult runWifiSetup() { return SetupResult::Cancelled; }

constexpr uint32_t start = 1797858000;  // Monday 10:00 in UTC-3
constexpr int boot = PIN_BTN_BOOT, pwr = PIN_BTN_PWR, alarm = PIN_RTC_INT;
constexpr int reminderFrames = 16320, meetingFrames = 38720;
static const char *output;

static String meeting(int offset, uint32_t key = 3141592653u, int duration = 1800) {
  char json[200];
  snprintf(json, sizeof json, R"({"s":%u,"e":%u,"k":%u,"g":2,"t":"Reunião de produto"})",
           start + offset, start + offset + duration, key);
  return json;
}

static void capture(const std::string &name, const Frame &frame) {
  if (!output) return;
  std::ofstream image(std::string(output) + "/" + name + ".pbm", std::ios::binary);
  image << "P4\n200 200\n";
  for (auto b : frame) image.put((char)~b);
  assert(image.good());
}

static void wake(uint32_t time, int pin = alarm, std::vector<Press> presses = {}) {
  board.epoch = time;
  board.ms = board.timer = 0;
  board.wakeSources = 0;
  board.wake = pin < 0 ? 0 : 1ULL << pin;
  board.presses = presses;
  board.frames.clear();
  board.tones.clear();
  cfg = Settings{};  // the firmware reloads NVS on every wake
  if (pin < 0) st = {};
  try {
    setup();
    assert(false && "setup did not enter deep sleep");
  } catch (const sim::Sleep &) {}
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
  cfg.lang = LANG_PT;
  cfg.theme = theme;
  cfg.syncMin = 0;
  cfg.reminders.count = count;
  clearChoices();
  saveSettings();
  wake(start - 1200, -1);
  assert(board.connections == 1 && st.lastSyncOk && st.n);
}

static void menuAndUpgrade() {
  init("[" + meeting(0) + "]", 0);
  // v1.1.0 stored just the first 13 bytes, through the theme.
  static_assert(offsetof(Settings, reminders) == 13);
  board.flash["cfg"].resize(13);
  wake(start - 1100);
  assert(!cfg.reminders.count && cfg.lang == LANG_PT && cfg.theme == THEME_PET);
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
  expectAlarm(start - 60);
  puts("PASS  v1.1.0 settings, real button navigation, editing, saving and alert inside the menu");
}

static void menuVersion() {
  // The actual top-level menus must show the running firmware even offline.
  init("[" + meeting(0) + "]");
  board.online = false;
  wake(start - 1100, pwr, {{pwr, 0}, {pwr, 1700}, {pwr, 2000}, {pwr, 2300}, {boot, 2600},
                          {boot, 3000, 700}, {boot, 4000, 700}});
  assert(board.connections == 1 && board.updates == 1);
  const auto menu = board.frames.at(0), settings = board.frames.at(4);
  const auto header = [](const char *title, const char *version) {
    Row blank{};
    epdOn();
    drawList(title, &blank, 1, 0, true, version);
    epdOff();
    return board.panel;
  };
  for (Str id : {S_MENU, S_SETTINGS}) {
    const auto &actual = id == S_MENU ? menu : settings;
    const auto expected = header(tr(id), fwVersion());
    assert(!memcmp(actual.data(), expected.data(), 20 * 25));
    assert(expected != header(tr(id), nullptr));
  }
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    cfg.lang = lang;
    for (int pct : {-1, 5, 65, 100}) {
      uiCharging = pct < 0 || pct == 100;
      uiBattPct = pct;
      // Locate the actual first lit pixel of the battery or USB indicator.
      // The digits have different widths in the Latin and Chinese fonts.
      const auto power = header("", nullptr);
      auto lit = [](const Frame &f, int x, int y) {
        return f[25 * y + x / 8] & (128 >> (x % 8));
      };
      int left = 200;
      for (int y = 0; y < 20; y++)
        for (int x = 0; x < left; x++)
          if (lit(power, x, y)) left = x;
      assert(left > 100 && left < 200);
      for (Str id : {S_MENU, S_SETTINGS}) {
        const auto plain = header(tr(id), nullptr);
        const auto version = header(tr(id), fwVersion());
        assert(plain != version);
        for (int y = 0; y < 20; y++)
          for (int x = left - 4; x < 200; x++)
            assert(lit(power, x, y) == lit(version, x, y));
        assert(!memcmp(&plain[500], &version[500], 4500));
        if (pct == 100 || (lang == LANG_PT && pct < 0))
          capture(std::string(id == S_MENU ? "menu-" : "ajustes-") + std::to_string(lang) +
                  "-" + std::to_string(pct), version);
      }
    }
  }
  puts("PASS  offline Menu and Settings version, all languages, charging, battery and USB");
}

static void reminders() {
  init("[" + meeting(0) + "]");
  expectAlarm(start - 600);
  board.online = false;
  auto free = board.panel;
  wake(start - 599);
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(start - 60);
  auto early = board.panel;
  capture("ten-minutes", early);
  wake(start - 595);
  assert(board.tones.empty() && board.frames.empty());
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
  wake(start + 320, boot, {{boot, 0}, {pwr, 1200}});
  assert(board.ms < 2000 && board.panel == busy && !board.flash.count("ended"));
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
  wake(start + 1798, boot, {{boot, 0}, {boot, 1900, 200}});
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
  expectAlarm(start - 60);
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
    wake(start + 300 + 10 * lang, boot, {{boot, 0}, {pwr, 1100}});
    assert(board.frames.size() == 2 && st.n == 1);
    capture("confirm-" + std::to_string(lang), board.frames.front());
  }
  cfg.lang = LANG_PT;
  cfg.showTitles = false;
  saveSettings();
  wake(start + 370, boot, {{boot, 0}, {pwr, 1100}});
  const auto hidden = board.frames.front();
  capture("private", hidden);
  cfg.showTitles = true;
  cfg.theme = THEME_DOOR;
  saveSettings();
  strcpy(st.ev[0].t, "Private");
  wake(start + 380, boot, {{boot, 0}, {pwr, 1100}});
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

int main(int argc, char **argv) {
  output = argc > 1 ? argv[1] : nullptr;
  menuAndUpgrade();
  menuVersion();
  reminders();
  earlyFinish();
  overlapping();
  fullHistory();
  syncAndSound();
  privacyAndControls();
  otaRename();
}
