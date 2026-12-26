// Exercise the real setup() from one wake to the next. The relay, radio,
// flash, buttons and peripherals are local stand-ins, never a live account.
#include "app.h"
#include "hardware.h"
#include <audit.h>
#include "ota.h"
#include "quintal_data.h"
#include <Adafruit_GFX.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <cstddef>
#include <fstream>
#include <set>

void setup();
using sim::board;
using sim::Frame;
using sim::Press;

void loadNetworks() {}
static WifiNet added{};
static String joining;  // every network tried by the Wi-Fi setup
static bool noNetworks = false, noCalendar = false;
int netCount() { return noNetworks ? 0 : added.ssid[0] ? 3 : 2; }
const WifiNet &netAt(int i) {
  static const WifiNet saved[] = {{"Home-test", "pw-test"}, {"Office-test", "pw-test"}};
  if (added.ssid[0] && !i--) return added;
  assert(i >= 0 && i < 2);
  return saved[i];
}
void forgetNet(int i) { board.forgotten = i; }
const char *calendarUrl() { return noCalendar ? nullptr : "https://example.invalid/?t=test"; }
bool hasCalendar() { return calendarUrl(); }
static Frame atWifiStart;
bool connectWifi() {
  assert(!board.hotspot);
  atWifiStart = board.panel;
  board.connections++;
  delay(board.networkDelay);
  board.wifiActive = board.online;
  st.wifiCached = board.online;
  if (board.online && board.network >= 0) st.netIdx = board.network;
  return board.online;
}
void wifiOff() { board.wifiActive = false; }
void addNet(const char *ssid, const char *pass) {
  assert(!board.replies.empty() && "unexpected network change");
  strlcpy(added.ssid, ssid, sizeof added.ssid);
  strlcpy(added.pass, pass, sizeof added.pass);
  st.wifiCached = noNetworks = false;
}
bool joinNet(int i, uint32_t, int32_t, const uint8_t *) {
  assert(!board.hotspot);
  joining += String(netAt(i).ssid) + "/" + netAt(i).pass + " ";
  delay(1000);
  const bool ok = strcmp(netAt(i).pass, "wrong password");
  st.wifiCached = board.wifiActive = ok;
  st.netIdx = i;
  if (!ok) setErr("%s", tr(S_E_PASS));
  return ok;
}
void setCalendarUrl(const char *url) {
  assert(!strcmp(url, "https://script.google.com/x?t=1"));
  noCalendar = false;
}

constexpr uint32_t start = 1797858000;  // Monday 10:00 in UTC-3
constexpr int plic = PIN_PLIC, ploc = PIN_PLOC, alarm = PIN_RTC_INT;
constexpr int reminderFrames = (2300 + 60) * 32, meetingFrames = (3460 + 60) * 32;
static const char *output;
static Lang sampleLanguage = LANG_PT;

static String meeting(int offset, uint32_t key = 3141592653u, int duration = 1800,
                      const char *title = nullptr) {
  char json[200];
  if (!title) title = sampleLanguage == LANG_EN ? "Product review" : "Reunião de produto";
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

static void wake(uint32_t time, int pin = alarm, std::vector<Press> presses = {},
                 const char *sequence = nullptr) {
  sim::sequence = sequence;
  board.epoch = time;
  board.ms = board.timer = 0;
  board.wakeSources = 0;
  board.wake = pin < 0 ? 0 : 1ULL << pin;
  board.presses = presses;
  board.frames.clear();
  board.shownAt.clear();
  board.scans.clear();
  board.netDrive.fill(0);
  board.holds.clear();
  board.fullRefreshes = board.blankings = board.inks = 0;
  board.tones.clear();
  board.toneTimes.clear();
  uiTapped = uiKnown = false;  // RAM does not survive deep sleep
  cfg = Settings{};  // the firmware reloads NVS on every wake
  inactive = {};
  if (pin < 0) st = {};
  try {
    setup();
    assert(false && "setup did not enter deep sleep");
  } catch (const sim::Sleep &) {}
  sim::sequence = nullptr;
  assert(!board.fallingEdge && !board.wifiActive);
  assert(!board.blankings);  // one full refresh is enough, always
  assert(board.wakeSources & (1ULL << ploc));
  assert(board.wakeSources & (1ULL << plic));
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

static void init(const String &events, int count = 2) {
  board = {};
  sim::ota = {};
  board.events = events;
  cfg = Settings{};
  inactive = {};
  cfg.lang = sampleLanguage;
  cfg.syncMin = 0;
  cfg.reminders.count = count;
  clearChoices();
  saveSettings();
  wake(start - 1200, -1);
  assert(board.connections == 1 && st.lastSyncOk && st.n);
}

struct Buttons {
  std::vector<Press> presses{{plic, 0}};
  uint32_t t = 200;
  void down(int n = 1) {
    while (n-- > 0) { presses.push_back({plic, t}); t += 500; }
  }
  void up() { presses.push_back({plic, t, 700}); t += 1000; }
  void select() { presses.push_back({ploc, t}); t += 500; }
  void back(int n = 1) {
    while (n-- > 0) { presses.push_back({ploc, t, 700}); t += 1000; }
  }
  void settings() { down(2); select(); }
  void tones() { settings(); down(3); select(); }
};

static bool lit(const Frame &f, int x, int y) {
  return f[25 * y + x / 8] & (128 >> (x % 8));
}

// While the timeline is visible, returning from a dialog in another
// minute advances the scale. Everything above the pin must stay put.
static bool sameAboveTimeline(const Frame &a, const Frame &b) {
  return !memcmp(a.data(), b.data(), 164 * 25);
}

// After losing Wi-Fi, only the top line changes to say that Ploc opens its setup.
static bool onlyAddsHint(const Frame &before, const Frame &after) {
  constexpr int top = 16 * 25;
  return memcmp(before.data(), after.data(), top) && !memcmp(before.data() + top, after.data() + top, 5000 - top);
}

// The labels beside the buttons, with their white rim. Measured here on purpose,
// so that a label that outgrows its place in the firmware fails.
static int keyLeft[2] = {200, 200};
static void expectKeys(const char *plic, const char *ploc, bool sync = false) {
  const char *words[] = {plic, ploc};
  for (int i : {0, 1}) {
    GFXcanvas1 canvas(1, 1);
    U8G2_FOR_ADAFRUIT_GFX font;
    font.begin(canvas);
    font.setFont(langIsCjk() ? u8g2_font_wqy12_t_gb2312 : u8g2_font_helvB08_tf);
    const int text = words[i] ? font.getUTF8Width(words[i]) + 5 : sync && i ? 14 : 0;
    keyLeft[i] = 200 - (8 + text + (i ? 11 : 9) + 6) - 2;
  }
}
static bool nearKeys(int x, int y) {
  return (y >= 121 && y < 147 && x >= keyLeft[0]) || (y >= 174 && x >= keyLeft[1]);
}

// The landing is the last of six poses and the first of up to four
// pulses towards the final image. A queued tap can skip earlier poses.
constexpr size_t DROP_POSES = 6, DRIVE_PULSES = 4;
constexpr size_t TURN_SCANS = DROP_POSES - 1 + DRIVE_PULSES;
// Idle in a menu: the button labels turn solid black, then they are gone.
constexpr int HIDE_FRAMES = 2;
// After a carousel step the whole panel is inked instead (not counted).
constexpr int REST_FRAMES = 1;
// Leaving the menu inks the whole panel once (not counted), then the status comes over it.
constexpr int EXIT_FRAMES = 1;
// After a tapped sync the labels turn solid black before the status comes back.
constexpr int CLEAN_FRAMES = 1;

static void checkLanding(const Frame &target, size_t begin, size_t end) {
  // v1.7.0 briefly redrew earlier text and icons after landing. Check every
  // scan from the first arrival, even when a second tap cut the motion short.
  size_t landed = begin;
  while (landed < end && board.scans.at(landed) != target) ++landed;
  assert(landed < end && landed - begin < DROP_POSES);
  for (size_t j = landed; j < end; ++j) assert(board.scans.at(j) == target);
  assert(end - landed <= DRIVE_PULSES);
}

// At rest, every small glyph has a clear gap to the outline on both
// sides. Check the five label rows separately from the battery and dots.
static void checkFiveDrops(const Frame &frame) {
  // Four items wait above the selected one. Nothing is left below it.
  for (int mid : {22, 51, 80, 114}) {
    int glyph = 0;
    for (int y = mid - 5; y <= mid + 5; ++y) {
      int left = 0, right = 0;
      for (int x = 0; x < 23; ++x) left += !lit(frame, x, y);
      for (int x = 36; x < 48; ++x) right += !lit(frame, x, y);
      assert(left && right && lit(frame, 23, y) && lit(frame, 35, y));
      for (int x = 24; x <= 34; ++x) glyph += !lit(frame, x, y);
    }
    assert(glyph > 0);
  }
  for (int y = 158; y <= 166; ++y)  // the selected one is hollow, with a thick rim
    assert(!lit(frame, 10, y) && !lit(frame, 48, y) && lit(frame, 14, y) && lit(frame, 44, y));
  for (int top : {14, 42, 70, 104, 146}) {
    int letters = 0;
    for (int y = top; y < top + 18; ++y)
      for (int x = 48; x < 134; ++x) letters += !lit(frame, x, y);
    assert(letters > 0);
  }
}

static void checkTurn(const std::string &title, int initial, int firstScan, bool reverse = false) {
  const bool still = cfg.motion == Motion::Off;
  const std::string prefix = (still ? "still-" : "drop3d-") + title;
  const int direction = reverse ? -1 : 1;
  constexpr int count = 7;  // both carousels
  assert(board.holds.size() == (still ? 0 : firstScan + count + 1u + !reverse));  // a short press ends with Ploc
  // The lower label changes its word on the last item. Allow for the widest.
  int widest = 200;
  for (auto word : {S_KEY_OPEN, S_EXIT, S_W_BACK}) {
    expectKeys(tr(S_KEY_NEXT), tr(word));
    widest = min(widest, keyLeft[1]);
  }
  keyLeft[1] = widest;
  for (int i = 0; i < count; i++) {
    const Frame &from = board.frames.at(initial + i), &to = board.frames.at(initial + i + 1);
    const std::string name = prefix + "-" + std::to_string((count + direction * (i + 1)) % count);
    assert(from != to);
    checkFiveDrops(to);
    if (!reverse) capture(name, to);
    if (still) continue;
    const size_t end = board.holds.at(firstScan + i);
    const size_t begin = i + firstScan ? board.holds.at(firstScan + i - 1) : 0;
    checkLanding(to, begin, end);
    assert(end - begin == TURN_SCANS);
    for (size_t j = begin; j < end; j++) {
      const auto &pose = board.scans.at(j);
      // The top icon can tilt into the first 20 rows, but the battery
      // and the footer stay fixed.
      assert(!memcmp(pose.data(), from.data(), 8 * 25));
      for (int y = 0; y < 20; ++y)
        for (int x = 134; x < 200; ++x) assert(lit(pose, x, y) == lit(from, x, y));
      for (int y = 185; y < 200; ++y)
        for (int x = 0; x < 200; ++x)
          if (!nearKeys(x, y)) assert(lit(pose, x, y) == lit(from, x, y));
      if (j - begin == 2) {
        // Halfway through a short press the filled drop is coming from above
        // while the last one sinks. A long press must invert that order.
        int balance = 0;
        for (int y = 112; y < 185; ++y)
          for (int x = 0; x < 48; ++x)
            if (!lit(pose, x, y)) balance += y < 151 ? 1 : -1;
        assert(direction * balance > 0);
      }
      if (j - begin < DROP_POSES - 1) {
        assert(pose != to && pose != (j == begin ? from : board.scans.at(j - 1)));
        capture(name + (reverse ? "-prev-" : "-next-") + std::to_string(j - begin), pose);
      }
    }
  }
}

static void carousel(Motion motion) {
  init("[" + meeting(0) + "]");
  cfg.motion = motion;
  saveSettings();
  Buttons m;
  m.down(7); m.up(); m.select();  // wrap to Meetings, long Plic to Exit
  wake(start - 1100, plic, m.presses, "Menu");
  assert(board.frames.size() == 9u + EXIT_FRAMES && board.fullRefreshes == 0);
  assert(board.frames[0] == board.frames[7] && board.frames[6] == board.frames[8]);
  checkTurn("main", 0, 0);
  Buttons s;
  s.settings(); s.down(7); s.up(); s.select(); s.back();
  wake(start - 1050, plic, s.presses, "Settings");
  assert(board.frames.size() == 13u + EXIT_FRAMES && board.fullRefreshes == 0);
  assert(board.frames[3] == board.frames[10] && board.frames[2] == board.frames[12]);
  checkTurn("settings", 3, 3);
  if (motion == Motion::On) {
    Buttons rm, rs;
    rs.settings();
    for (int i = 0; i <= 7; i++) { rm.up(); rs.up(); }
    rm.back(); rs.back(); rs.back();
    wake(start - 1000, plic, rm.presses);
    checkTurn("main", 0, 0, true);
    wake(start - 950, plic, rs.presses);
    checkTurn("settings", 3, 3, true);
  }
  assert(board.connections == 1 && board.tones.empty());
}

static void checkMenuExit() {
  const size_t end = board.frames.size();
  assert(end > EXIT_FRAMES && board.frames.at(end - 2) != board.frames.at(end - 1) && board.inks);
  assert(board.frames.at(end - 1) == board.panel);
}

// Short pulses must add up to the difference between two settled images.
static void checkNetDrive(const Frame &from, const Frame &to) {
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 200; ++x)
      assert(board.netDrive[(25 * y + x / 8) * 8 + 7 - x % 8] == 8 * (!!lit(to, x, y) - !!lit(from, x, y)));
}

static void dropGhosting() {
  init("[" + meeting(5 * 3600) + "]");
  cfg.motion = Motion::On;
  saveSettings();
  const Frame sleeping = board.panel;
  for (int dir : {-1, 1}) {
    Buttons b;
    for (int i = 0; i < 14; ++i) dir < 0 ? b.up() : b.down();
    if (dir > 0) b.back();  // otherwise let the menu time out
    wake(start - 1100, plic, b.presses);
    const size_t last = 14;  // the button labels leave without a burst
    assert(board.holds.size() == last && board.frames[0] == board.frames[14]);
    checkNetDrive(board.frames[0], board.frames[last]);
    checkMenuExit();
    assert(board.panel == sleeping && board.fullRefreshes == 0);
  }
  // Interrupt the descent, then reverse it with a long Plic.
  board.scanMs = 30;
  wake(start - 980, plic, {{plic,0}, {plic,200}, {plic,410,750}, {ploc,2000,700}}, "Reverse");
  assert(board.holds.size() == 2 && board.holds[0] < TURN_SCANS);
  checkLanding(board.frames.at(1), 0, board.holds[0]);
  checkLanding(board.frames.at(2), board.holds[0], board.holds[1]);
  assert(board.frames[0] == board.frames[2]);
  for (int pulses : board.netDrive) assert(pulses == 0);
  checkMenuExit();
  assert(board.panel == sleeping && board.connections == 1);
  puts("PASS  zero net short pulses on all 40000 pixels after two rotations and interrupted reverse, one inked frame on exit");
  // Tap and release during settling, once every pose has been sent.
  wake(start - 950, plic, {{plic,0}, {plic,200}, {plic,660}, {ploc,1900,700}});
  assert((board.holds == std::vector<size_t>{TURN_SCANS, 2 * TURN_SCANS}));
  checkLanding(board.frames.at(1), 0, board.holds[0]);
  checkLanding(board.frames.at(2), board.holds[0], board.holds[1]);
  assert(board.frames.size() == 3 + EXIT_FRAMES && board.fullRefreshes == 0);
  checkMenuExit();
  const Frame second = board.frames.at(2);
  board.scanMs = 0;
  Buttons b;
  b.down(2); b.back();
  wake(start - 930, plic, b.presses);
  assert(board.frames.at(2) == second && board.panel == sleeping);
  puts("PASS  captions and icons stay put after landing, taps during settling are preserved");
}

// The icons beside the buttons come with a click and leave after one idle
// second, without a redraw of their own on the way in.
static void buttonDrops() {
  // Inside the lower label, right beside the edge, where no menu screen has anything else.
  const auto present = [](const Frame &f) { return !lit(f, 197, 180) && !lit(f, 197, 194); };
  for (auto motion : {Motion::Off, Motion::On}) {
    const bool moving = motion == Motion::On;
    init("[" + meeting(5 * 3600) + "]");
    cfg.motion = motion;
    saveSettings();
    const Frame sleeping = board.panel;
    expectKeys(tr(S_KEY_NEXT), tr(S_KEY_OPEN));
    Buttons quick;
    quick.down(); quick.back();
    wake(start - 1100, plic, quick.presses);
    const Frame first = board.frames.at(0), second = board.frames.at(1);
    assert(present(first) && present(second));

    // Idle, then click again. The labels turn black where they are, then they
    // are gone, and the click brings them back in its own drawing.
    Buttons slow;
    slow.t = 6000;
    slow.down(); slow.back();
    wake(start - 1050, plic, slow.presses, moving ? "Icons" : nullptr);
    const Frame inked = board.frames.at(1), idle = board.frames.at(2);
    assert(board.frames.at(0) == first && board.frames.at(3) == second);
    assert(board.frames.size() == 4 + EXIT_FRAMES && board.fullRefreshes == 0);
    assert(board.holds.size() == (moving ? 1u : 0u) && board.panel == sleeping);
    for (int y = 0; y < 200; ++y)
      for (int x = 0; x < 200; ++x) {
        if (!nearKeys(x, y)) assert(lit(idle, x, y) == lit(first, x, y));
        // The ink covers the labels and their rims, and nothing else.
        assert(nearKeys(x, y) ? !lit(inked, x, y) : lit(inked, x, y) == lit(idle, x, y));
      }
    capture("icons-inked", inked);
    capture(moving ? "icons-gone" : "icons-gone-still", idle);
    if (moving) {
      // On the way in, a pixel changes color at most twice.
      for (int y = 129; y < 200; ++y)
        for (int x = 130; x < 200; ++x) {  // right of the captions
          int flips = 0;
          bool last = lit(idle, x, y);
          for (size_t i = 0; i < board.holds[0]; ++i) {
            const bool now = lit(board.scans[i], x, y);
            flips += now != last;
            last = now;
          }
          assert(!nearKeys(x, y) || flips <= 2);
        }
      for (int i = 0; i < 6; ++i) capture("icons-in-" + std::to_string(i), board.scans[i]);
    }

    // A click just before, during or after their way out counts exactly once.
    // The menu opens right after the press, so sweep across the moment they leave.
    board.scanMs = 30;
    bool before = false, interrupted = false, after = false;
    for (uint32_t late = 100 + KEYS_MS - 100; late <= 100 + KEYS_MS + 700; late += 20) {
      wake(start - 1000, plic, {{plic, 0}, {plic, late}, {ploc, 4500, 700}});
      const auto &frames = board.frames;
      assert(frames.at(0) == first && std::count(frames.begin(), frames.end(), second) == 1);
      // The click waits for nothing but the drawing in progress.
      const size_t at = std::find(frames.begin(), frames.end(), second) - frames.begin();
      assert(at >= 1 && at <= 3);
      for (size_t i = 1; i < at; ++i) assert(frames[i] == (i == 1 ? inked : idle));
      assert(frames.size() == at + 1 + REST_FRAMES + EXIT_FRAMES);  // they leave again before the menu closes
      before |= at == 1;
      interrupted |= at == 2;
      after |= at == 3;
      assert(board.panel == sleeping);
    }
    assert(before && interrupted && after);
    board.scanMs = 0;

    // Settings values run under the drops and must come back whole.
    Buttons list;
    list.settings(); list.down(4); list.select();  // Battery is on the row beside Plic
    expectKeys(tr(S_KEY_NEXT), tr(S_KEY_SELECT));
    const size_t shown = 8;
    list.t += 4000; list.back(); list.back(); list.back();
    wake(start - 950, plic, list.presses);
    const Frame covered = board.frames.at(shown), values = board.frames.at(shown + 2);  // after the ink
    int text = 0;
    for (int y = 0; y < 200; ++y) {
      for (int x = 0; x < 200; ++x) {
        if (nearKeys(x, y)) text += y < 147 && !lit(values, x, y);
        else assert(lit(values, x, y) == lit(covered, x, y));
      }
    }
    assert(text > 10 && present(covered) && !present(values));
    capture("icons-gone-list", values);

    // A question keeps them until it is answered.
    wake(start + 5 * 3600 + 1);
    const Frame busy = board.panel;
    wake(start + 5 * 3600 + 60, ploc, {{ploc, 0}});
    assert(board.ms >= CONFIRM_S * 1000 && board.frames.size() == 2);
    assert(present(board.frames.at(0)) && sameAboveTimeline(board.panel, busy));
  }
  puts("PASS  button icons on click, gone after one idle second, clicks on the way out, values underneath");
}

// Another menu screen comes over a black panel. A step on the same screen never
// blinks. Its traces go once the menu rests, and a waiting click comes first.
static void menuTraces() {
  for (auto motion : {Motion::Off, Motion::On}) {
    const bool moving = motion == Motion::On;
    init("[" + meeting(5 * 3600) + "]");
    cfg.motion = motion;
    saveSettings();
    Buttons b;
    b.down(5); b.up(); b.back();
    wake(start - 1100, plic, b.presses);
    assert(board.inks == 1 && board.fullRefreshes == 0);  // just the exit
    b = {};
    b.settings(); b.down(2); b.back(); b.back();  // Settings and back
    wake(start - 1080, plic, b.presses);
    assert(board.inks == 3);
    b = {};
    b.settings(); b.select(); b.down(3); b.t += 3000; b.back(); b.back(); b.back();  // a list and back, no blink at rest
    wake(start - 1060, plic, b.presses);
    assert(board.inks == 5);

    // Resting after a step blinks the panel once. Resting without one does not.
    b = {};
    b.t = 6000;
    b.down(); b.t += 4000; b.back();
    wake(start - 1040, plic, b.presses);
    const size_t step = 1 + HIDE_FRAMES;
    assert(board.inks == 2 && board.frames.size() == step + 1 + REST_FRAMES + EXIT_FRAMES);
    assert(!lit(board.frames.at(step), 197, 180) && lit(board.frames.at(step + 1), 197, 180));  // no labels left
    b = {};
    b.down(2); b.t += 4000; b.back();
    wake(start - 1020, plic, b.presses);
    const Frame rested = board.frames.at(board.frames.size() - EXIT_FRAMES - 1);
    // A click during the blink still counts once.
    board.scanMs = 60;
    for (uint32_t late = 1500; late < 3500; late += 20) {
      wake(start - 1000, plic, {{plic, 0}, {plic, 200}, {plic, late}, {ploc, 9000, 700}});
      assert(std::count(board.frames.begin(), board.frames.end(), board.frames.at(0)) == 1);
      assert(board.frames.at(board.frames.size() - EXIT_FRAMES - 1) == rested && board.fullRefreshes == 0);
    }
    board.scanMs = 0;
  }
  // Scrolling a long list row by row never blinks. Going around its end does.
  String many = "[";
  for (int i = 0; i < 12; ++i) many += (i ? "," : "") + meeting(i * 3600, i + 1);
  init(many + "]");
  assert(st.n == 12);
  for (bool wraps : {false, true}) {
    Buttons b;
    b.select(); b.down(12);  // to Back, the last row
    if (wraps) { b.down(); b.up(); }
    b.back(); b.back();
    wake(start - 1100, plic, b.presses);
    assert(board.inks == (wraps ? 5 : 3) && board.fullRefreshes == 0);
  }
  puts("PASS  menu screens change over a black panel, steps never blink, one blink at rest or around the end of a list");
}

// Whatever the badge has drawn since it woke is still in memory. Only the first
// drawing of a wake can need a full refresh, and only for an unknown picture.
static void knownPictures() {
  for (auto motion : {Motion::Off, Motion::On}) {
    init("[" + meeting(0) + "]");
    cfg.motion = motion;
    saveSettings();
    // A sync that changes the calendar on the panel, with its button labels.
    const Frame before = board.panel;
    board.events = "[" + meeting(600) + "]";
    wake(start - 1100, ploc, {{ploc, 0}});
    assert(st.ev[0].s == start + 600 && board.panel != before && !board.fullRefreshes);
    // The labels of the tapped sync turn black, then the new status is there.
    assert(!lit(board.frames.at(board.frames.size() - 1 - CLEAN_FRAMES), 190, 178) && board.frames.back() == board.panel);
    const Frame changed = board.panel;
    st.shownHash = 0;
    wake(start - 1100);
    assert(board.fullRefreshes == 1 && board.panel == changed);  // same as a clean drawing
    // The menu opens during a sync that changes the calendar.
    board.events = "[" + meeting(900) + "]";
    board.networkDelay = 1000;
    wake(start - 1090, ploc, {{ploc, 0}, {plic, 900}, {ploc, 2200, 700}});
    assert(st.ev[0].s == start + 900 && !board.fullRefreshes && board.inks == 1);
    board.networkDelay = 0;
    // A scheduled sync draws nothing before the calendar changes.
    board.events = "[" + meeting(1200) + "]";
    st.nextSyncAt = start - 1085;
    wake(start - 1085);
    assert(st.ev[0].s == start + 1200 && board.fullRefreshes == 1 && board.frames.size() == 1);
    // USB mode and back.
    const Frame status = board.panel;
    wake(start - 1080, plic, {{plic, 0, 1400}, {plic, 5000}});
    assert(!board.fullRefreshes && board.frames.at(0) != status && sameAboveTimeline(board.panel, status));
    // A new battery reading or the cable still cleans the panel, once.
    board.adc -= 30;
    wake(start - 1070);
    assert(board.fullRefreshes == 1 && board.frames.size() == 1);
    board.usb = true;
    wake(start - 1060, ploc, {{ploc, 0}});
    assert(board.fullRefreshes == 1);
    board.usb = false;
    // A lost calendar and its recovery.
    board.online = false;
    wake(start - 1050, -1);
    assert(board.fullRefreshes == 1);
    board.online = true;
    wake(start - 1040, ploc, {{ploc, 0}});
    assert(!board.fullRefreshes && st.lastSyncOk);
  }
  puts("PASS  no flash after the first drawing of a wake, changed calendar, USB mode, one refresh for battery and cable");
}

static Buttons motionRow() {
  Buttons b;
  b.settings(); b.down(4); b.select(); b.down(4);
  return b;
}

static void motionSettings() {
  init("[" + meeting(0) + "]");
  assert(cfg.motion == Motion::Off);
  Buttons one;
  one.down(); one.back();
  wake(start - 1170, plic, one.presses);
  assert(board.holds.empty() && board.frames.size() == 2 + EXIT_FRAMES);
  const Frame still = board.frames.at(1);
  // One tap on Animations toggles it in place, without a picker.
  for (int i = 0; i < 3; ++i) {
    auto b = motionRow();
    b.select(); b.back(); b.back(); b.back();
    const uint32_t now = start - 1100 + i * 60;
    wake(now, plic, b.presses);
    const Motion expected = i == 1 ? Motion::Off : Motion::On;
    assert(cfg.motion == expected && board.flash.at("cfg").at(23) == (uint8_t)expected);
    assert(board.holds.size() == (i == 1 ? 8 : 0));
    const auto &before = board.frames.at(12), &after = board.frames.at(13);
    assert(before != after && !memcmp(before.data(), after.data(), 88 * 25));
    assert(!memcmp(&before[110 * 25], &after[110 * 25], 90 * 25));
    capture(i == 1 ? "animations-off" : "animations-on", after);
    checkMenuExit();  // also when turning animations off before exiting
    wake(now + 5);
    assert(cfg.motion == expected && board.frames.empty());
  }
  wake(start - 900, plic, one.presses);
  assert(board.holds.size() == 1 && board.frames.at(1) == still);
  // A new tap during the fall must advance exactly one more position.
  board.scanMs = 30;
  wake(start - 800, plic, {{plic,0}, {plic,200}, {plic,410}, {ploc,1500,700}});
  assert(board.frames.size() == 3 + EXIT_FRAMES && board.holds.size() == 2);
  assert(board.holds[0] < TURN_SCANS && board.holds[1] - board.holds[0] == TURN_SCANS);
  const auto afterTwo = board.frames[2];
  // A slow panel must not turn a quick tap into a long press.
  board.scanMs = 80;
  wake(start - 780, plic, {{plic,0}, {plic,200}, {plic,320}, {ploc,2200,700}});
  assert(board.frames.size() == 3 + EXIT_FRAMES && board.frames[2] == afterTwo);
  board.scanMs = 30;
  wake(start - 750, plic, {{plic,0}, {plic,200}, {plic,410,750}, {ploc,2000,700}});
  assert(board.frames.size() == 3 + EXIT_FRAMES && board.frames[0] == board.frames[2]);
  board.scanMs = 0;
  Buttons normal;
  normal.down(2); normal.back();
  wake(start - 700, plic, normal.presses);
  assert(afterTwo == board.frames[2] && board.connections == 1);
  Buttons many;
  many.down(22); many.back();
  wake(start - 680, plic, many.presses);
  assert(board.fullRefreshes == 1 && board.holds.size() == 21);
  assert(board.frames.size() == 23 + EXIT_FRAMES && board.frames[1] == board.frames[22]);
  // Due exactly on the way out: the ink still comes first, then one full refresh.
  Buttons due;
  due.down(19); due.back();
  wake(start - 660, plic, due.presses);
  assert(board.fullRefreshes == 1 && board.frames.size() == 20 + EXIT_FRAMES);
  checkMenuExit();
  puts("PASS  animation switch, identical static layout, queued taps, long presses, slow display and cleanup between animations");
}

// The selected drop bursts and its ink becomes the black that clears the panel.
static void plocBurst() {
  const auto count = [](const Frame &f) {
    int n = 0;
    for (auto b : f) n += 8 - __builtin_popcount(b);
    return n;
  };
  for (auto motion : {Motion::On, Motion::Off}) {
    init("[" + meeting(0) + "]");
    cfg.motion = motion;
    saveSettings();
    const Frame sleeping = board.panel;
    Buttons b;
    b.select(); b.t += 1000; b.back(); b.back();  // Meetings, before the labels leave
    wake(start - 1100, plic, b.presses, motion == Motion::On ? "Ploc" : nullptr);
    assert(sameAboveTimeline(board.panel, sleeping) && !board.fullRefreshes);
    // Into the list, back to the menu and out. The burst adds no black of its own.
    assert(board.inks == 3);
    if (motion == Motion::Off) {
      assert(board.holds.empty() && board.scans.empty());
      continue;
    }
    assert(board.holds.size() == 1);
    const auto &scans = board.scans;
    for (size_t i = 1; i < board.holds[0]; ++i) {
      assert(count(scans[i]) >= count(scans[i - 1]));
      if (i > 1) for (size_t k = 0; k < 5000; ++k) assert(!(scans[i][k] & ~scans[i - 1][k]));  // ink never retreats
    }
    assert(count(scans[board.holds[0] - 1]) == 40000);
    for (int i = 0; i < 5; ++i) capture("ploc-" + std::to_string(i), scans[i]);
    // A click that is already waiting goes straight to black.
    board.scanMs = 60;
    wake(start - 1050, plic, {{plic, 0}, {ploc, 300}, {plic, 480}, {ploc, 4000, 700}, {ploc, 6000, 700}});
    assert(board.holds.size() == 1 && sameAboveTimeline(board.panel, sleeping));
    board.scanMs = 0;
  }
  puts("PASS  the selected drop bursts into the black before the next screen, only with animations, and yields to a click");
}

// The battery estimate starts over when the RTC memory does, but its log stays.
static void batterySince() {
  init("[" + meeting(0) + "]");
  wake(start - 1100);
  const uint32_t unplugged = start + 100 * 3600;
  board.usb = true;
  wake(unplugged - 1800);
  board.usb = false;
  const int full = board.adc;
  for (int i = 0; i < 6; ++i) {
    board.adc = full - 12 * i;
    wake(unplugged + i * 3600);
  }
  assert(st.battRefT == unplugged && st.battRefPct > uiBattPct);
  const int first = st.battRefPct;
  wake(unplugged + 6 * 3600, -1);  // a restart after an update
  assert(st.battRefT == unplugged && st.battRefPct == first);
  board.adc = full;
  puts("PASS  battery estimate goes back to when the cable came off, even after a restart");
}

static void rapidMenuTaps() {
  init("[" + meeting(0) + "]");
  cfg.motion = Motion::On;
  saveSettings();
  Buttons reference;
  reference.down(6); reference.select();  // Six steps from Meetings land on Exit.
  wake(start - 1100, plic, reference.presses);
  const auto normal = board.frames;
  assert(normal.size() == 7 + EXIT_FRAMES && normal[6] != normal[5]);
  checkMenuExit();

  auto burst = [](uint32_t gap, int taps = 6, bool select = true) {
    Buttons b;
    for (int i = 0; i < taps; ++i) {
      b.presses.push_back({plic, b.t, 50});
      b.t += 50 + gap;
    }
    if (select) b.select();  // Ploc can finish while earlier Plic taps are still pending
    return b;
  };
  // Let the last tap of a burst land on Exit. Pause, then take one
  // isolated step to Meetings. Both drops must play all six poses.
  board.scanMs = 30;
  auto pause = burst(40, 6, false);
  pause.t += 5000;
  pause.down(); pause.back();
  wake(start - 1100, plic, pause.presses, "PWR");
  // The button labels leave during the pause, without a burst.
  assert(board.holds.size() == 7 && board.frames.at(5) == normal[5]);
  for (auto [frame, hold] : {std::pair{6, 5}, {6 + REST_FRAMES + 1, 6}}) {
    const auto &target = normal.at(frame == 6 ? 6 : 0);
    assert(board.frames.at(frame) == target);
    assert(board.holds[hold] - board.holds[hold - 1] == TURN_SCANS);
    checkLanding(target, board.holds[hold - 1], board.holds[hold]);
  }
  // Short pulses balance out everywhere but under the labels. Those came back
  // with the last step and left at regular strength, which is not counted here.
  expectKeys(tr(S_KEY_NEXT), tr(S_KEY_OPEN));
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 200; ++x)
      if (!nearKeys(x, y)) assert(board.netDrive[(25 * y + x / 8) * 8 + 7 - x % 8] == 0);

  for (uint32_t scan : {12u, 25u, 30u, 45u, 80u}) {
    board.scanMs = scan;
    for (uint32_t gap : {40u, 60u, 100u}) {
      wake(start - 1100, plic, burst(gap).presses);
      assert(board.holds.size() == 7 && board.frames == normal && board.ms < 11000);
      for (size_t i = 0; i < 6; ++i)  // then Ploc on Exit
        checkLanding(normal.at(i + 1), i ? board.holds[i - 1] : 0, board.holds[i]);
      assert(board.connections == 1 && board.tones.empty());
    }
  }
  // All seven taps land during a full repaint, when the badge cannot tell what
  // the panel shows.
  board.fullRefreshMs = 800;
  st.shownHash = 0;
  wake(start - 1100, plic, burst(40).presses);
  assert(board.frames == normal && board.ms < 11000);
  board.fullRefreshMs = 0;

  // Five taps and Ploc must open the battery chart, before Exit.
  auto battery = burst(40, 5);
  battery.t = 11000;
  battery.select(); battery.back();
  wake(start - 1100, plic, battery.presses);
  assert(board.frames.size() == 8 + EXIT_FRAMES && board.frames.at(5) == normal[5]);
  assert(board.frames.at(6) != normal[5] && board.frames.at(7) == normal[5]);

  // Ignore contact bounce on both edges, reverse a step, then wrap around.
  wake(start - 1100, plic, {{plic,0}, {plic,200,5}, {plic,210,50}, {plic,265,5},
                           {plic,310,50}, {plic,400,700}, {plic,1150,50},
                           {plic,1240,50}, {plic,1330,50}, {plic,1420,50},
                           {plic,1510,50}, {plic,1600,50}, {ploc,9500,700}});
  assert(board.holds.size() == 9 && board.frames.at(9) == normal[0]);
  assert(board.frames.at(1) == normal[1] && board.frames.at(2) == normal[2]);
  for (int i = 1; i <= 6; ++i) assert(board.frames.at(i + 2) == normal[i]);
  checkNetDrive(board.frames.at(0), board.frames.at(9));
  checkMenuExit();

  // The same navigation works without rapid scans and in ordinary lists.
  cfg.motion = Motion::Off;
  saveSettings();
  board.scanMs = 180;
  wake(start - 1100, plic, burst(40).presses);
  assert(board.holds.empty() && board.frames.size() == 7 + EXIT_FRAMES && board.ms < 11000);
  for (int i = 0; i < 7; ++i) assert(board.frames[i] == normal[i]);
  Buttons list;
  list.settings(); list.down(4); list.select();
  for (int i = 0; i < 5; ++i) { list.presses.push_back({plic, list.t, 50}); list.t += 90; }
  list.select(); list.t += 2500; list.back(); list.back(); list.back();
  wake(start - 1100, plic, list.presses);
  assert(cfg.batteryDisplay == BatteryDisplay::Percent && cfg.motion == Motion::Off);
  assert(board.connections == 1 && board.tones.empty());
  puts("PASS  five or six rapid taps then Ploc, 15 timing pairs, full refresh, bounce, hold, wrap and list navigation");
}

static void motionUpgrade() {
  static_assert(sizeof(Settings) == 26 && offsetof(Settings, legacyTheme) == 12);
  static_assert(offsetof(Settings, motion) == 23 && offsetof(Settings, weatherEnabled) == 25);
  init("[" + meeting(0) + "]");
  auto &saved = board.flash.at("cfg");
  const auto original = saved;
  const auto visible = board.panel;
  for (int legacy : {0, 1, 2, 255}) {
    for (int effect : {0, 1, 2, 3, 4, 255}) {
      saved.at(12) = legacy;
      saved.at(23) = effect;
      const auto before = saved;
      wake(start - 1190);
      const bool animated = legacy != 255 && (effect == 0 || effect == 1 || effect == 3);
      assert(cfg.motion == (animated ? Motion::On : Motion::Off));
      assert(cfg.legacyTheme == 1 && cfg.reminders.count == 2);
      assert(cfg.showTitles == (legacy != 2) && (board.panel == visible) == cfg.showTitles);
      assert(saved == before);  // a wake doesn't write NVS
      saveSettings();
      auto expected = original;
      expected.at(5) = legacy != 2;
      expected.at(23) = animated ? 3 : 2;
      assert(saved == expected);
      saved = original;
    }
  }
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    cfg.lang = lang;
    cfg.motion = Motion::On;
    saveSettings();
    auto b = motionRow();
    b.back(); b.back(); b.back();
    wake(start - 1150 + lang * 20, plic, b.presses);
    capture("animations-lang-" + std::to_string(lang), board.frames.at(12));
    assert(cfg.motion == Motion::On);
    checkMenuExit();
  }
  puts("PASS  migration of old layouts, animation preferences, malformed IDs and title privacy");
}

static void menuStart() {
  init("[" + meeting(0) + "]", 0);
  wake(start - 6, plic, {{plic,0}, {ploc,14000,700}});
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
  assert(!cfg.reminders.count && cfg.lang == sampleLanguage && cfg.legacyTheme == 1);
  expectAlarm(start - 900);

  std::vector<Press> buttons = {{plic, 0}};
  uint32_t t = 200;
  auto down = [&]() { buttons.push_back({plic, t}); t += 250; };
  auto select = [&]() { buttons.push_back({ploc, t}); t += 250; };
  auto back = [&]() { buttons.push_back({ploc, t, 700}); t += 900; };
  down(); down(); select();          // Settings
  down(); down(); select();          // Reminders
  select(); select();                // Count = 2
  down(); select();                  // First reminder
  select(); down(); select();        // 10 -> 11 -> 10
  back(); back(); back(); back();
  wake(start - 1000, plic, buttons);
  assert(cfg.reminders.count == 2 && cfg.reminders.minutes[0] == 10 && cfg.reminders.minutes[1] == 1);
  assert(st.nextSyncAt == UINT32_MAX && board.connections == 1);
  // The title returns to "10 min" while the cursor moves from +1 to -1.
  auto sameTitle = [&](int i, int j) {
    return memcmp(board.frames.at(i).data(), board.frames.at(j).data(), 20 * 25) == 0;
  };
  assert(!sameTitle(10, 11) && sameTitle(10, 13));
  capture("menu", board.frames.at(0));
  capture("ajustes", board.frames.at(3));
  capture("settings", board.frames.at(8));
  capture("editor", board.frames.at(10));
  expectAlarm(start - 900);
  wake(start - 605, plic, {{plic, 0}, {ploc, 9000, 700}});  // still in the menu at 09:50
  assert(cfg.reminders.count == 2 && cfg.reminders.minutes[0] == 10 && cfg.reminders.minutes[1] == 1);
  assert(board.tones == std::vector<int>{reminderFrames} && board.connections == 1);
  expectAlarm(start - 540);
  puts("PASS  v1.1.0 settings, real button navigation, editing, saving and alert inside the menu");
}

// The actual width of the power readout varies by font, charge and cable.
// Its left edge is the first contrasting pixel in the right half of a plain header.
static void checkPower(const Frame &plain, const Frame &actual, int rows = 20, int offset = 0) {
  int left = 200;
  for (int y = 0; y < rows; y++)
    for (int x = 100; x < left; x++)
      if (lit(plain, x, y) != lit(plain, 0, 0)) left = x;
  assert(left > 100 && left < 200);
  for (int y = 0; y < rows; y++)
    for (int x = left - 4; x < 200; x++)
      assert(lit(plain, x, y) == lit(actual, x, y + offset));
}

static Frame header(const char *title) {
  Row blank{};
  epdOn();
  drawList(title, &blank, 1, 0, true);
  epdOff();
  return board.panel;
}

static void menuVersion() {
  // The real menu must show the running firmware under Info, even offline.
  init("[" + meeting(0) + "]");
  board.online = false;
  Buttons b;
  b.down(4); b.up(); b.up(); b.select(); b.back(); b.back();
  wake(start - 1100, plic, b.presses);
  assert(board.connections == 1 && board.updates == 1);
  const auto menu = board.frames.at(0), info = board.frames.at(4), settings = board.frames.at(7);
  const auto tag = std::string("v") + fwVersion();
  auto checkVersion = [&](const Frame &frame) {
    expectKeys(tr(S_KEY_NEXT), tr(S_KEY_OPEN));
    GFXcanvas1 stamp(142, 20);
    U8G2_FOR_ADAFRUIT_GFX font;
    font.begin(stamp);
    font.setFont(langIsCjk() ? u8g2_font_wqy12_t_gb2312 : u8g2_font_helvR08_tf);
    font.setFontMode(1);
    font.setForegroundColor(1);
    font.drawUTF8(0, 12, tag.c_str());
    int ink = 0;
    for (int y = 0; y < 20; ++y)
      for (int x = 0; x < 142; ++x) {
        if (nearKeys(x + 58, y + 159)) continue;
        const bool marked = !lit(frame, x + 58, y + 159);
        assert(marked == stamp.getPixel(x, y));
        ink += marked;
      }
    assert(ink > 0);
  };
  auto checkFooter = [](const Frame &frame, bool submenu, int selected) {
    expectKeys(tr(S_KEY_NEXT), tr(selected < 6 ? S_KEY_OPEN : submenu ? S_W_BACK : S_EXIT));
    // Only Settings names itself in the footer. No version in either.
    int text = 0;
    for (int y = 185; y < 200; ++y)
      for (int x = 0; x < 200; ++x)
        if (!lit(frame, x, y) && !nearKeys(x, y)) {
          assert(submenu && x < 108);
          ++text;
        }
    assert((text > 0) == submenu);
    // The position climbs from the bottom at the right edge. The selected dot
    // is solid, all others have hollow centers, and no label covers them.
    for (int i = 0; i < 7; ++i) {
      const int y = 109 - i * 13;
      assert(!lit(frame, 190, y) && !nearKeys(192, y + 2));
      assert(lit(frame, 192, y) == (i != selected));
      for (int row = y - 6; row <= y + 6; ++row) assert(lit(frame, 187, row));  // clear of the captions
    }
  };
  const auto top = header("");
  checkPower(top, menu);
  checkPower(top, settings);
  checkFooter(menu, false, 0);
  checkFooter(info, false, 4);
  checkFooter(settings, true, 0);
  checkVersion(info);
  capture("info-version", info);
  const MenuItem items[] = {{S_MEETINGS, "1/1"}, {S_WIFI}, {S_SETTINGS}, {S_UPDATES, "Auto"},
                            {S_INFO, tag.c_str()}, {S_BATTERY, "100%"}, {S_EXIT}};
  const MenuItem prefs[] = {{S_GROUP_SYNC, "30 min"}, {S_GROUP_WHICH}, {S_REMINDERS, "2"},
                            {S_TONES}, {S_GROUP_SCREEN},
                            {S_WEATHER, "Rio de Janeiro"}, {S_W_BACK}};
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    cfg.lang = lang;
    cfg.motion = Motion::On;
    for (auto mode : {BatteryDisplay::Both, BatteryDisplay::Percent, BatteryDisplay::Icon}) {
      cfg.batteryDisplay = mode;
      for (int pct : {-1, 5, 65, 100}) {
        uiCharging = pct < 0 || pct == 100;
        uiBattPct = pct;
        const auto power = header("");
        for (bool submenu : {false, true}) {
          epdOn();
          drawCarousel(submenu ? tr(S_SETTINGS) : nullptr, submenu ? prefs : items,
                       7, 1, true, 0);
          epdOff();
          checkPower(power, board.panel);
          for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 130; ++x) assert(lit(board.panel, x, y));
          checkFooter(board.panel, submenu, 1);
          if (mode == BatteryDisplay::Both && (pct == 100 || (lang == LANG_PT && pct < 0)))
            capture(std::string(submenu ? "ajustes-" : "menu-") + std::to_string(lang) +
                    "-" + std::to_string(pct), board.panel);
        }
      }
    }
    // Long translated labels must clear even the widest charging indicator.
    uiCharging = true;
    uiBattPct = 100;
    cfg.batteryDisplay = BatteryDisplay::Both;
    const auto charged = header("");
    for (bool submenu : {false, true}) {
      const auto begin = board.scans.size();
      const auto rows = submenu ? prefs : items;
      const char *footer = submenu ? tr(S_SETTINGS) : nullptr;
      const int n = 7;
      epdOn();
      drawCarousel(footer, rows, n, 0, true, 0);
      for (int dir : {1, -1}) {
        for (int i = 1; i <= n; ++i) {
          const int selected = (n + dir * i) % n;
          const size_t first = board.scans.size();
          drawCarousel(footer, rows, n, selected, false, dir);
          checkLanding(board.panel, first, board.scans.size());
          checkFiveDrops(board.panel);
          checkFooter(board.panel, submenu, selected);
          if (!submenu && rows[selected].label == S_INFO) checkVersion(board.panel);
        }
      }
      epdOff();
      assert(board.scans.size() == begin + TURN_SCANS * 2 * n);
      for (size_t i = begin; i < board.scans.size(); ++i) checkPower(charged, board.scans[i]);
    }
  }
  puts("PASS  five visible drops, Info subtitle, single-row footer, six languages, three power layouts, charging and USB");
}

static void batterySettings() {
  init("[" + meeting(5 * 3600) + "]");
  static_assert(offsetof(Settings, batteryDisplay) == 24);  // v1.4.0
  auto &saved = board.flash.at("cfg");
  saved.resize(24);
  saved.at(23) = 1;  // animated in v1.4.0
  wake(start - 1180);
  assert(cfg.batteryDisplay == BatteryDisplay::Both && cfg.motion == Motion::On);
  assert(cfg.lang == sampleLanguage && cfg.reminders.count == 2);
  cfg.motion = Motion::On;
  saveSettings();
  saved.at(24) = 255;
  wake(start - 1160);
  assert(cfg.batteryDisplay == BatteryDisplay::Both && cfg.motion == Motion::On);
  const auto original = board.panel;
  Buttons b;
  b.settings(); b.down(4); b.select(); b.down(5); b.select();
  b.back(); b.back(); b.back();
  uint32_t now = start - 1100;
  for (auto mode : {BatteryDisplay::Percent, BatteryDisplay::Icon, BatteryDisplay::Both}) {
    const auto last = board.panel;
    const uint32_t oldHash = st.shownHash;
    wake(now, plic, b.presses);
    assert(cfg.batteryDisplay == mode && saved.at(24) == (uint8_t)mode);
    assert(board.panel != last && oldHash != st.shownHash);
    assert(!memcmp(&last[500], &board.panel[500], 4500));
    // The row and every subsequent screen pick up the new readout immediately.
    const auto &selected = board.frames.at(14);
    assert(memcmp(board.frames.at(13).data(), selected.data(), 500));
    checkPower(board.panel, selected, 13, 3);
    checkPower(board.panel, board.frames.at(15), 13, 3);
    checkPower(board.panel, board.frames.at(16), 13, 3);
    assert(board.connections == 1);
    const auto suffix = std::to_string((int)mode);
    capture("battery-" + suffix, selected);
    capture("battery-menu-" + suffix, board.frames.at(16));
    capture("battery-settings-" + suffix, board.frames.at(15));
    capture("battery-sleep-" + suffix, board.panel);
    bool outline = true;
    for (int x = 177; x < 193; ++x) outline &= !lit(board.panel, x, 3) && !lit(board.panel, x, 11);
    assert(outline == (mode != BatteryDisplay::Percent));
    if (mode == BatteryDisplay::Icon)
      for (int y = 0; y < 20; ++y)
        for (int x = 100; x < 177; ++x) assert(lit(board.panel, x, y));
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
      for (int x = 179; x < 191; x++) {
        assert(!lit(full, x, 10));
        assert(!lit(low, x, 10) == (x == 179));
      }
    }
  }
  puts("PASS  battery selection, v1.4.0 migration, invalid data, save, reboot, 5%, 100% and USB");
}

static void checkBubbleChange(const Frame &a, const Frame &b, bool tick = false, int top = 5, bool keys = false) {
  expectKeys(tr(S_KEY_MENU), nullptr, true);
  bool changed = false;
  for (int y = 0; y < (tick ? 164 : 200); ++y)
    for (int x = 0; x < 200; ++x) {
      if (lit(a, x, y) == lit(b, x, y) || (keys && nearKeys(x, y))) continue;
      assert(x >= 3 && x <= 74 && y >= top && y <= top + 40);
      changed = true;
    }
  assert(changed);
}

// The largest illustration is 118 x 116. A featured meeting places it higher.
struct Area { int x, y, w = 118, h = 116; };
// Only a tapped sync has the button labels, and they can cover a corner of it.
static bool underKeys(int x, int y) { return uiTapped && nearKeys(x, y); }
static void expectSyncKeys() { expectKeys(tr(S_KEY_MENU), nullptr, true); }
static Area artwork(bool agenda) { return agenda ? Area{76, 14} : Area{73, 32}; }

// A sync swaps the bubble and the illustration. Battery, availability,
// weather, title and timeline must stay exactly where they were.
static void checkSyncChange(const Frame &idle, const Frame &syncing, bool agenda = true) {
  expectSyncKeys();
  const auto art = artwork(agenda);
  const int top = agenda ? 5 : 20;
  int bubble = 0, picture = 0;
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 200; ++x) {
      if (lit(idle, x, y) == lit(syncing, x, y) || underKeys(x, y)) continue;
      const bool inBubble = x >= 3 && x <= 74 && y >= top && y <= top + 40;
      const bool inArt = x >= art.x && x < art.x + art.w && y >= art.y && y < art.y + art.h;
      assert(inBubble || inArt);
      ++(inBubble ? bubble : picture);
    }
  assert(bubble && picture);
}

// The generated sprite, and nothing else, fills the artwork area. The
// language decides what goes inside the flag.
static bool shows(const Frame &frame, const quintal::Sprite &art, bool agenda = true) {
  expectSyncKeys();
  const auto area = artwork(agenda);
  const int left = area.x + (area.w - art.width) / 2, top = area.y + 58 - art.height / 2;
  const bool flag = &art == &quintal::holiday_flag || &art == quintal::holiday_flag.sync;
  for (int y = area.y; y < area.y + area.h; ++y)
    for (int x = max(area.x, 75); x < area.x + area.w; ++x) {  // right of the bubble
      if (&frame == &atWifiStart && underKeys(x, y)) continue;
      const int i = x - left, j = y - top;
      if (flag && i >= 58 && i < 116 && j >= 10 && j < 50) continue;
      const bool ink = i >= 0 && i < art.width && j >= 0 && j < art.height &&
                       art.bits[(art.width + 7) / 8 * j + i / 8] & (128 >> (i % 8));
      if (ink == lit(frame, x, y)) return false;
    }
  return true;
}

// During a sync she is in the very same scene, now with her calendar.
static bool showsPair(const Frame &idle, const Frame &syncing, const quintal::Sprite &art, bool agenda = true) {
  return shows(idle, art, agenda) && shows(syncing, *art.sync, agenda) && !shows(syncing, art, agenda);
}

static bool sameAroundIcon(const Frame &a, const Frame &b, int top = 5) {
  expectSyncKeys();
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 200; ++x)
      if (!underKeys(x, y) && (x < 7 || x > 27 || y < top + 2 || y > top + 21) && lit(a, x, y) != lit(b, x, y)) return false;
  return true;
}

// Away from the drop icon, the first scan already aims at the final picture.
// Each changed pixel gets four pulses one way and no other pixel moves.
static void checkSyncDrive(const Frame &from, const Frame &to, int top = 5) {
  for (const auto &scan : board.scans) assert(sameAroundIcon(scan, to, top));
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 200; ++x) {
      if (underKeys(x, y) || (x >= 7 && x <= 27 && y >= top + 2 && y <= top + 21)) continue;
      const int way = lit(to, x, y) - lit(from, x, y);
      assert(lit(board.drivenWhite, x, y) == (way > 0) && lit(board.drivenBlack, x, y) == (way < 0));
      assert(board.netDrive[(25 * y + x / 8) * 8 + 7 - x % 8] == 8 * way);
    }
}

static void bootFeedback() {
  for (auto mode : {BatteryDisplay::Both, BatteryDisplay::Percent, BatteryDisplay::Icon}) {
    init("[" + meeting(0) + "]");
    cfg.motion = Motion::On;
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
      wake(now + 10, ploc, {{ploc, 0}}, mode == BatteryDisplay::Icon ? (reminder ? "Countdown" : "BOOT") : nullptr);
      assert(!uiSyncing && board.connections == before + 1 && board.tones.empty());
      assert(board.fullRefreshes == 0 && board.holds == std::vector<size_t>{TURN_SCANS});
      assert(board.frames.size() == 2 + CLEAN_FRAMES && atWifiStart == board.frames.front());
      assert(board.frames.at(2) == sleeping);
      expectSyncKeys();
      for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x)
          assert(nearKeys(x, y) ? !lit(board.frames.at(1), x, y) : lit(board.frames.at(1), x, y) == lit(atWifiStart, x, y));
      assert(board.panel == sleeping && atWifiStart != sleeping);
      assert(showsPair(sleeping, atWifiStart, quintal::idle));
      checkSyncDrive(sleeping, atWifiStart);
      for (int i = 0; i < int(TURN_SCANS); ++i) {
        const auto &frame = board.scans.at(i);
        checkSyncChange(sleeping, frame);
        if (i < 6) {
          assert(frame != (i ? board.scans.at(i - 1) : sleeping));
          capture(name + "-" + std::to_string(i), frame);
        }
        if (i >= 5) assert(frame == atWifiStart);
      }
    }
    board.online = false;
    const auto last = board.panel;
    wake(start - 570, ploc, {{ploc, 0}});
    assert(st.fails == 1 && onlyAddsHint(last, board.panel) && board.holds.size() == 1);
    assert(!uiSyncing && atWifiStart != last);
  }
  init("[" + meeting(0) + "]");
  const auto sleeping = board.panel;
  wake(start - 1150, ploc, {{ploc, 0}});
  assert(cfg.motion == Motion::Off && board.holds.empty() && board.fullRefreshes == 0);
  assert(board.frames.size() == 3 + CLEAN_FRAMES && board.frames.at(1) == atWifiStart && board.panel == sleeping);
  assert(board.frames.front() != sleeping && board.frames.front() != atWifiStart);
  assert(sameAroundIcon(board.frames.front(), atWifiStart));
  checkSyncChange(sleeping, atWifiStart);
  cfg.motion = Motion::On;
  saveSettings();
  board.usb = true;  // change the battery indicator so the retained image cannot be reconstructed
  wake(start - 1100, ploc, {{ploc, 0}});
  assert(board.fullRefreshes == 1 && board.holds == std::vector<size_t>{TURN_SCANS - 1});
  assert(board.frames.size() == 3 + CLEAN_FRAMES && board.frames.at(1) == atWifiStart && !uiSyncing);
  checkSyncDrive(board.frames.front(), atWifiStart);  // the full refresh already showed the picture
  assert(showsPair(board.panel, atWifiStart, quintal::charging));
  checkSyncChange(board.panel, atWifiStart);
  st.nextSyncAt = start - 590;
  wake(start - 590);
  assert(board.holds.empty() && board.tones == std::vector<int>{reminderFrames});
  wake(start + 1);
  wake(start + 90, ploc, {{ploc, 0}, {plic, 1000}, {ploc, 1500}});
  assert(board.frames.size() == 3 && board.holds.empty());  // confirmation, then cancel
  wake(start + 110, plic, {{plic, 0, 1400}});
  assert(board.holds.empty() && board.ms >= MAINTENANCE_S * 1000);
  puts("PASS  Ploc drop before Wi-Fi, slow/failed sync, countdown, still mode and other wake paths");
}

// Opening the menu replaces the status picture without a flash. The panel mock
// checks that the rebuilt picture is what the panel really had: only the pixels
// that differ may be driven. An unknown picture still gets a full refresh.
static void menuOpening() {
  const std::vector<Press> visit = {{plic, 0}, {ploc, 200, 700}};
  Frame menu;
  const auto open = [&](uint32_t at, int flashes) {
    wake(at, plic, visit);
    assert(board.fullRefreshes == flashes && board.frames.at(0) != board.panel);
    assert(board.ms < 1300);  // no wait for a USB log reader before the first key
    menu = board.frames.at(0);
  };
  for (auto motion : {Motion::Off, Motion::On}) {
    init("[" + meeting(0) + "]");
    cfg.motion = motion;
    saveSettings();
    open(start - 1100, 0);
    const Frame clean = [&] { st.shownHash = 0; open(start - 1090, 1); return menu; }();
    capture(motion == Motion::On ? "menu-opened" : "menu-opened-still", clean);
    // The timeline and the countdown were drawn some minutes ago.
    wake(start - 599);
    open(start - 430, 0);
    assert(menu == clean);
    wake(start + 1);
    open(start + 700, 0);  // in a meeting
    board.usb = true;  // the cable adds a bolt that is not on the panel yet
    open(start + 760, 1);
    board.usb = false;
  }
  init("[" + meeting(5 * 3600) + "]");
  wake(start + 14 * 3600);  // asleep at midnight
  open(start + 14 * 3600 + 1800, 0);
  board.online = false;
  wake(start + 14 * 3600 + 3600, -1);  // the error screen
  assert(!st.lastSyncOk);
  open(start + 14 * 3600 + 3660, 0);  // the sync after it fails again
  board.online = true;

  // Plic during a sync nobody asked for: no mark on the panel. If the calendar
  // changed meanwhile, the old picture can no longer be rebuilt.
  for (bool changed : {false, true}) {
    init("[" + meeting(0) + "]");
    cfg.syncMin = 15;
    saveSettings();
    st.nextSyncAt = start - 1100;
    board.networkDelay = 1000;
    if (changed) board.events = "[" + meeting(600) + "]";
    wake(start - 1100, alarm, {{plic, 500}, {ploc, 1700, 700}});
    assert(board.connections == 2 && board.frames.size() >= 2);
    assert(board.fullRefreshes == changed);
  }

  // A sync that crosses into the inactive hours with a reminder up. The sync
  // scene changes there, but the mood does not.
  for (bool menu : {false, true}) {
    init("[" + meeting(14 * 3600 + 300) + "]");
    cfg.reminders.count = 1;
    cfg.reminders.minutes[0] = 30;
    cfg.countdown = false;
    inactive.from = 23 * 60 + 40;
    saveSettings();
    const uint32_t night = start + 13 * 3600 + 40 * 60;
    wake(night - 60);
    board.networkDelay = 6000;
    std::vector<Press> presses = {{ploc, 0}};
    if (menu) presses.insert(presses.end(), {{plic, 3000}, {ploc, 7000, 700}});
    wake(night - 3, ploc, presses);
    assert(board.fullRefreshes == 0 && board.epoch + board.ms / 1000 > night);
  }
  puts("PASS  menu opens without a flash from every known picture, right after the press, with a full refresh otherwise");
}

static void powerDuringSync() {
  init("[" + meeting(0) + "]");
  cfg.motion = Motion::On;
  saveSettings();
  const auto sleeping = board.panel;
  board.scanMs = 25;
  board.networkDelay = 1000;
  for (uint32_t press : {240u, 900u}) {  // during the drop, then during Wi-Fi
    wake(start - 1100 + press / 10, ploc, {{ploc, 0}, {plic, press}, {ploc, 2200, 700}});
    assert(board.frames.size() == 2 + EXIT_FRAMES && board.holds.size() == 1);
    checkMenuExit();
    assert(board.frames[0] == atWifiStart && board.frames[1] != sleeping && sameAboveTimeline(board.panel, sleeping));
    assert(showsPair(board.panel, atWifiStart, quintal::idle));
    assert(board.fullRefreshes == 0 && board.ms < 4000);
  }
  // Plic consumed by a reminder must not open the menu after sync.
  wake(start - 598, ploc, {{ploc, 0}, {plic, 950}});
  assert(board.tones.size() == 1 && board.tones[0] < reminderFrames);
  assert(board.ms < 4000 && board.fullRefreshes == 0 && board.connections == 4);
  puts("PASS  Plic during Ploc animation and Wi-Fi opens the menu, silencing an alert does not");
}

static void reminders() {
  init("[" + meeting(0) + "]");
  expectAlarm(start - 900);
  board.online = false;
  wake(start - 899);
  assert(board.tones.empty() && board.connections == 1 && !board.fullRefreshes);
  expectAlarm(start - 600);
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
    checkBubbleChange(before, board.panel, true);
    expectAlarm(start - (mins - 1) * 60);
    capture("minute-" + std::to_string(mins), board.panel);
  }
  wake(start - 59);
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(start);
  capture("one-minute", board.panel);
  assert(free != early && early != board.panel);
  checkBubbleChange(free, early, true);
  checkBubbleChange(early, board.panel, true);
  wake(start + 1);
  assert(board.tones == std::vector<int>{meetingFrames});
  expectAlarm(start + 300);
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
  wake(start - 1070, plic, b.presses);
  assert(!cfg.countdown && !cfg.reminders.sound && cfg.reminders.count == 5);
  capture("five-reminders", board.frames.at(6));
  capture("countdown-off-list", board.frames.at(9));
  expectAlarm(start - 900);
  wake(start - 899);
  assert(board.tones.empty() && board.frames.size() == 1 && !cfg.countdown);
  expectAlarm(start - 600);
  capture("steps", board.panel);
  const auto step = board.panel;
  wake(start - 839);  // unscheduled wake in the same step
  assert(sameAboveTimeline(step, board.panel) && board.tones.empty() && board.connections == 1);
  expectAlarm(start - 600);
  cfg.reminders.sound = true;
  saveSettings();
  wake(start - 599);
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(start - 300);
  puts("PASS  all five reminders, scrolling, silent step display and no minute wakes when disabled");
}

static void reminderBalloon() {
  uiTapped = false;  // a scheduled sync has only the balloon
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
      View v{Screen::Free};
      v.now = start - 3600;
      v.next = &st.ev[0];
      v.battPct = pct;
      render(v);
      const auto normal = board.panel;
      uiSyncing = true;
      render(v);
      uiSyncing = false;
      const auto syncing = board.panel;
      checkSyncChange(normal, syncing);
      if (mode == BatteryDisplay::Both && pct == 100)
        capture("sync-" + std::to_string(lang), board.panel);
      v.reminders.consider(cfg.reminders, v.now, start);
      render(v);
      const auto reminder = board.panel;
      checkBubbleChange(normal, reminder);
      if (mode == BatteryDisplay::Both)
        capture("bar-" + std::to_string(lang) + "-" + std::to_string(pct), reminder);
      uiSyncing = true;
      render(v);
      uiSyncing = false;
      // A single balloon, with Ploc taking precedence over the countdown.
      assert(board.panel == syncing && board.panel != reminder);
      checkPower(normal, reminder, 13);
      cfg.motion = Motion::On;
      render(v);
      renderSyncStart(&v, v);
      assert(board.panel == syncing);
      renderSwap(v, true, v, false);
      assert(board.panel == reminder);
    }
  }
  puts("PASS  60-minute badge across six languages, charging, USB and sync");
}

static void tones() {
  init("[" + meeting(0) + "]");
  static_assert(offsetof(Settings, reminderTone) == 20);
  static_assert((int)Ringtone::Drops == 0 && (int)Ringtone::Plink == 3 && (int)Ringtone::Chirp == 4);
  cfg.chime = cfg.reminders.sound = false;
  saveSettings();
  board.flash["cfg"].resize(20);  // v1.3.0
  wake(start - 1100);
  assert(!cfg.chime && !cfg.reminders.sound && cfg.reminders.count == 2);
  assert(cfg.motion == Motion::Off && cfg.countdown);
  assert(cfg.meetingTone == Ringtone::Call && cfg.reminderTone == Ringtone::Drops);
  wake(start - 599);
  assert(board.tones.empty());
  // One name, one sound, whichever alert plays it.
  for (int i = 0; i < (int)Ringtone::Count; i++) {
    const auto tone = (Ringtone)i;
    std::vector<int16_t> first;
    for (auto kind : {Chime::Reminder, Chime::Meeting}) {
      cfg.meetingTone = cfg.reminderTone = tone;
      playChime(kind);
      assert(board.samples.size() == (chimeDurationMs(tone) + 60) * 32);
      int peak = 0;
      for (int sample : board.samples) peak = max(peak, abs(sample));
      assert(peak > 8000 && peak < 20000);
      assert(board.samples.front() == 0 && board.samples.back() == 0);
      if (first.empty()) first.assign(board.samples.begin(), board.samples.end());
      else assert(std::equal(first.begin(), first.end(), board.samples.begin(), board.samples.end()));
    }
    captureSound("tone-" + std::to_string(i));
  }
  // The three sounds that v1.18 used for a start under a shared name keep playing.
  for (int saved = 0; saved < (int)Ringtone::Count; saved++) {
    init("[" + meeting(0) + "]");
    board.flash["cfg"][20] = board.flash["cfg"][21] = saved;
    wake(start - 1100);
    assert((int)cfg.reminderTone == saved && savedStart(cfg.meetingTone) == (Ringtone)saved);
    if (saved == 3) assert(cfg.meetingTone == Ringtone::PlicPloc);
    if (saved == 4) assert(cfg.meetingTone == Ringtone::Hello);
    if (saved == 5) assert(cfg.meetingTone == Ringtone::Serenade);
    saveSettings();
    assert(board.flash["cfg"][20] == saved && board.flash["cfg"][21] == saved);
  }

  init("[" + meeting(0) + "]");
  Buttons b;
  b.tones();
  b.select(); b.down(2); b.select();       // Lembretes > Clássicos
  b.down(); b.select(); b.t += 5600;       // Pulso
  b.back(2); b.down(); b.select();         // Início, na linha dos Clássicos
  b.up(); b.up(); b.select();              // Tintinha
  b.down(2); b.select(); b.t += 1400;      // Plic-ploc
  b.back(5);
  wake(start - 1070, plic, b.presses);
  assert((board.tones == std::vector<int>{5460 * 32, 1210 * 32}));
  capture("ringtones", board.frames.at(7));
  capture("reminder-picker", board.frames.at(8));
  capture("pulse", board.frames.at(13));
  capture("start-picker", board.frames.at(17));
  wake(start - 599);
  assert(cfg.reminderTone == Ringtone::Pulse && cfg.meetingTone == Ringtone::PlicPloc);
  assert(board.tones == std::vector<int>{5460 * 32});
  wake(start - 59, alarm, {{plic, 600}});
  assert(board.tones.size() == 1 && board.tones[0] > 0 && board.tones[0] < 32000);
  assert(board.ms >= 680 && board.ms < 1000 && board.connections == 1);
  wake(start + 1);
  assert(board.tones == std::vector<int>{1210 * 32});
  // A sound saved by newer firmware plays the default, and stays saved for its return.
  const auto newer = board.flash["cfg"][20] = board.flash["cfg"][21] = (uint8_t)Ringtone::Count;
  wake(start + 2);
  assert(cfg.reminderTone == Ringtone::Drops && cfg.meetingTone == Ringtone::Call);
  assert(board.flash["cfg"][20] == newer && board.flash["cfg"][21] == newer);
  // Every name, next to its check box and duration, and beside its group.
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    init("[" + meeting(0) + "]");
    cfg.lang = lang;
    saveSettings();
    GFXcanvas1 canvas(1, 1);
    U8G2_FOR_ADAFRUIT_GFX font;
    font.begin(canvas);
    font.setFont(langIsCjk() ? u8g2_font_wqy14_t_gb2312 : u8g2_font_helvR12_tf);
    for (int i = 0; i < (int)Ringtone::Count; ++i)
      assert(font.getUTF8Width(tr((Str)(S_TONE_DROPS + i))) + font.getUTF8Width("5,4 s") < 194 - 24 - 6);
    const char *groups[] = {"Tintinha", "Rabisco", tr(S_TONES_CLASSIC)};
    for (int i = 0; i < (int)Ringtone::Count; ++i)
      for (const char *group : groups)
        assert(font.getUTF8Width(group) + font.getUTF8Width(tr((Str)(S_TONE_DROPS + i))) < 194 - 12);
    Buttons bird;
    bird.tones();
    bird.select(); bird.down(); bird.select();  // Rabisco
    bird.down(3); bird.select(); bird.t += 4800;
    bird.back(5);
    wake(start - 1080, plic, bird.presses);
    assert(cfg.reminderTone == Ringtone::Serenade);
    capture("tones-" + std::to_string(lang), board.frames.at(14));
    capture("tone-groups-" + std::to_string(lang), board.frames.at(15));
  }
  puts("PASS  v1.3.0 mute migration, tone picker, audible PCM, interruption and independent saved sounds");
}

static void previewControls(Chime kind) {
  const bool reminder = kind == Chime::Reminder;
  const std::vector<std::vector<Ringtone>> groups{
      {Ringtone::Drops, Ringtone::Plink, Ringtone::PlicPloc},
      {Ringtone::Chirp, Ringtone::Hello, Ringtone::Birdsong, Ringtone::Serenade},
      {Ringtone::Call, Ringtone::Pulse}};
  const int home = reminder ? 0 : 2, silent = groups.size();  // the defaults come first in their group
  int heard = 0;
  for (int g = 0; g <= silent; g++) {
    for (int i = 0; i < (g == silent ? 1 : (int)groups[g].size()); i++) {
      init("[" + meeting(0) + "]");
      Buttons b;
      b.tones();
      if (!reminder) b.down();
      b.select();
      for (int n = g; n < home; n++) b.up();
      b.down(max(0, g - home));
      b.select();
      if (g < silent) {
        b.down(i);
        b.select();
        // Stop each preview with Plic or Ploc. Its button must not also move
        // the cursor or replay the just-selected tone.
        b.presses.push_back({i % 2 ? plic : ploc, b.t - 100});
        b.back();
      }
      b.back(4);
      wake(start - 1080, plic, b.presses);
      // Replaying the tone already checked by default needs no panel refresh.
      const size_t opened = (reminder ? 8 : 9) + abs(g - home) + 1;
      const size_t selected = opened + (g == silent ? 0 : i + (g != home || i));
      assert(board.frames.size() == selected + (g == silent ? 4 : 5) + EXIT_FRAMES);
      if (reminder) assert(cfg.chime && cfg.meetingTone == Ringtone::Call);
      else assert(cfg.reminders.sound && cfg.reminderTone == Ringtone::Drops);
      assert(g == silent ? board.tones.empty() : board.tones.size() == 1 && board.tones[0] < 16000);
      capture(std::string(reminder ? "choice-" : "start-choice-") + std::to_string(g) + "-" + std::to_string(i), board.frames.at(selected));
      wake(reminder ? start - 599 : start + 1);
      assert((reminder ? cfg.reminders.sound : cfg.chime) == (g != silent));
      if (g == silent) assert(board.tones.empty());
      else {
        const Ringtone tone = groups[g][i];
        assert((reminder ? cfg.reminderTone : cfg.meetingTone) == tone);
        assert(board.tones.size() == 1 && board.tones[0] == (int)(chimeDurationMs(tone) + 60) * 32);
        heard |= 1 << (int)tone;
      }
    }
  }
  assert(heard == (1 << (int)Ringtone::Count) - 1);  // no sound is missing from the menu
}

static void earlyFinish() {
  init("[" + meeting(0) + "," + meeting(5400) + "]");
  wake(start + 1);
  wake(start + 300);
  auto busy = board.panel;
  capture("busy", busy);
  const auto choices = board.flash["choices"];
  const auto settings = board.flash["cfg"];
  board.online = false;
  wake(start + 300, ploc, {{ploc, 0}});
  assert(board.ms >= 10000 && board.frames.size() == 2 && board.panel == busy);
  const auto prompt = board.frames[0];
  assert(prompt != busy && !board.flash.count("ended"));
  capture("confirm", prompt);
  wake(start + 320, ploc, {{ploc, 0}, {plic, 1200}, {ploc, 1700}});
  assert(board.ms < 2000 && board.panel == busy && !board.flash.count("ended"));
  assert(board.frames.size() == 3 && board.frames.front() == prompt);
  const auto cancel = board.frames.at(1);
  capture("cancel", cancel);
  assert(!memcmp(prompt.data(), cancel.data(), 120 * 25));
  assert(!lit(prompt, 164, 138) && lit(prompt, 164, 173));
  assert(lit(cancel, 164, 138) && !lit(cancel, 164, 173));
  wake(start + 330, ploc, {{ploc, 0}, {ploc, 1200, 750}});
  assert(board.panel == busy && !board.flash.count("ended"));
  wake(start + 360, ploc, {{ploc, 0}, {ploc, 1200}});
  assert(board.frames.front() == prompt && board.panel != busy && board.panel != prompt);
  assert(board.connections == 1 && board.tones.empty() && st.n == 1 && st.ev[0].s == start + 5400);
  assert(board.flash["choices"] == choices && board.flash["cfg"] == settings);
  expectAlarm(start + 600);
  const auto available = board.panel;
  capture("available", available);

  board.online = true;
  wake(start + 400, ploc, {{ploc, 0}});  // outside a meeting, Ploc still syncs
  assert(board.connections == 2 && board.panel == available && st.n == 1);
  wake(start + 420, -1);  // cold reboot and fresh calendar, same occurrence still returned
  assert(st.n == 1 && sameAboveTimeline(board.panel, available));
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

static void quintalScenes() {
  init("[" + meeting(0) + "]");
  View v{Screen::Free};
  v.now = start - 1200;
  v.battPct = 65;
  std::vector<Frame> pictures;
  auto check = [&](const std::string &name) {
    render(v);
    capture("quintal-" + name, board.panel);
    // No permanent top band. The small power readout is on the right.
    for (int y = 0; y < 5; ++y)
      for (int x = 0; x < 76; ++x) assert(lit(board.panel, x, y));
    Frame picture{};
    for (int y = 24; y < 140; ++y) memcpy(&picture[25 * y + 10], &board.panel[25 * y + 10], 14);
    for (const auto &other : pictures) assert(picture != other);
    pictures.push_back(picture);
  };
  for (auto mood : {Mood::Normal, Mood::Happy, Mood::Party, Mood::Sleep, Mood::Focus,
                    Mood::Tired, Mood::Sick, Mood::Hungry, Mood::Eating}) {
    v.mood = mood;
    v.cur = mood == Mood::Focus || mood == Mood::Tired ? &st.ev[0] : nullptr;
    v.screen = v.cur ? Screen::Busy : Screen::Free;
    v.next = mood == Mood::Normal ? &st.ev[0] : nullptr;
    v.now = v.cur ? start + 60 : start - 1200;
    v.stale = mood == Mood::Sick;
    v.battPct = mood == Mood::Hungry ? 10 : 65;
    uiCharging = mood == Mood::Eating;
    check("mood-" + std::to_string((int)mood));
  }
  uiCharging = false;
  v.mood = Mood::Holiday;
  // Use the real holiday table. Prefer the sample language where possible.
  bool seen[C_LANTERN + 1]{}, flag[LANG_COUNT]{};
  for (int i = 0; i < LANG_COUNT; ++i) {
    cfg.lang = (sampleLanguage + i) % LANG_COUNT;
    for (int day = 20454; day < 20454 + 365; ++day) {  // 2026
      if (!holidayOn(day, v.holiday)) continue;
      const Costume c = v.holiday.costume;
      if (c == C_FLAG && !flag[cfg.lang]) {
        const auto hash = viewHash(v);
        v.holiday.costume = C_NONE;
        assert(viewHash(v) != hash);
        v.holiday.costume = c;
        check("flag-" + std::to_string(cfg.lang));
        if (!seen[c]) capture("quintal-holiday-" + std::to_string(c), board.panel);
        flag[cfg.lang] = true;
      } else if (!seen[c]) check("holiday-" + std::to_string(c));
      seen[c] = true;
    }
  }
  assert(pictures.size() == 9 + 10 + LANG_COUNT);
  puts("PASS  nine moods, eleven holiday costumes, six localized flags and a borderless idle screen");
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
  for (auto mood : {Mood::Normal, Mood::Happy, Mood::Sleep}) {
    v.mood = mood;
    for (int p = 0; p < 3; ++p) {
      next.s = start + (p == 2 ? 24 : p == 1 ? 5 : 0) * 3600;
      v.now = p == 2 ? start + 11 * 3600 : next.s - 1200;
      if (mood == Mood::Happy) next.s += 2 * 3600;
      next.e = next.s + 1800;
      v.period = (Period)p;
      Frame plain{};
      for (int k = 0; k < (int)Sky::Count; ++k) {
        static constexpr int temps[] = {0, 25, 23, 19, 13, 16, 18, 21, -3, 15};
        v.conditions = k ? Conditions{(Sky)k, (int8_t)(temps[k] + (p == 1 ? 3 : p == 2 ? -4 : 0)),
                                     (uint8_t)(p != 2)} : Conditions{};
        render(v);
        if (!k) plain = board.panel;
        assert(!memcmp(board.panel.data(), plain.data(), 13 * 25));
        assert(!memcmp(&board.panel[150 * 25], &plain[150 * 25], 50 * 25));
        const auto key = std::to_string(p) + "-" + std::to_string(k);
        const char *state = mood == Mood::Happy ? "happy" : mood == Mood::Sleep ? "sleep" : "normal";
        capture(std::string("quintal-") + state + "-" + key, board.panel);
        if (k && mood == (p == 2 ? Mood::Sleep : Mood::Normal)) capture("weather-" + key, board.panel);
        // Compare only the artwork. Ignore the greeting, reading, time and title.
        Frame picture{};
        for (int y = 14; y < 132; ++y) {
          for (int x : {195, 199}) assert(lit(board.panel, x, y));
          for (int x = 76; x < 195; ++x)
            if (lit(board.panel, x, y)) picture[25 * y + x / 8] |= 128 >> (x % 8);
        }
        for (const auto &other : art) assert(picture != other);
        art.push_back(picture);
      }
    }
  }
  assert(art.size() == 90);  // 81 forecasts and nine offline scenes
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
      for (int y = 14; y < 132; ++y)
        assert(!memcmp(&board.panel[25 * y + 10], &special[25 * y + 10], 15));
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
  checkBubbleChange(active, board.panel);
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    cfg.lang = lang;
    uiCharging = true;
    v.battPct = 100;
    v.conditions = {Sky::Storm, -10, 1};
    render(v);
    const Frame storm = board.panel;
    capture("weather-lang-" + std::to_string(lang), storm);
    v.conditions = {};
    render(v);
    assert(storm != board.panel);
    checkPower(board.panel, storm, 13);
  }
  uiCharging = false;
  puts("PASS  81 weather scenes, nine offline scenes, all six languages, special moods and reminders");
}

static void endMenu() {
  init("[" + meeting(0) + "]");
  cfg.motion = Motion::On;
  saveSettings();
  wake(start + 1);
  const auto busy = board.panel;
  wake(start + 240, ploc, {{ploc, 0}, {plic, 8600}});
  assert(board.ms >= 10000 && board.ms < 11000 && sameAboveTimeline(board.panel, busy));
  assert(board.frames.size() == 3 && board.fullRefreshes == 0);
  const auto ok = board.frames.front(), cancel = board.frames[1];
  wake(start + 270, ploc, {{ploc, 0}, {plic, 700, 750}, {ploc, 1900}});
  assert(sameAboveTimeline(board.panel, busy) && board.frames[1] == cancel && !board.flash.count("ended"));
  // Ploc while the e-paper panel is updating the selection still cancels.
  board.scanMs = 160;
  wake(start + 300, ploc, {{ploc, 0}, {plic, 1100}, {ploc, 1320}});
  assert(board.ms < 4000 && sameAboveTimeline(board.panel, busy) && !board.flash.count("ended"));
  board.scanMs = 0;
  wake(start + 330, ploc, {{ploc, 0}, {plic, 800}, {plic, 1500}, {ploc, 2300}});
  assert(board.frames.size() == 4 && board.frames[0] == ok && board.frames[1] == cancel);
  assert(board.frames[2] == ok && !sameAboveTimeline(board.panel, busy) && board.flash.count("ended"));
  assert(board.connections == 1 && !st.n && board.tones.empty());
  puts("PASS  end menu defaults to OK, Plic wraps both ways, Ploc selects during refresh, fixed timeout");
}

static void overlapping() {
  init("[" + meeting(0) + "," + meeting(300, 62) + "]");
  wake(start + 401);
  const auto busy = board.panel;
  wake(start + 450, ploc, {{ploc, 0}, {ploc, 1200}});
  assert(st.n == 1 && st.ev[0].k == 62 && board.panel != busy);
  expectAlarm(start + 600);
  const auto stillBusy = board.panel;
  wake(start + 480, ploc, {{ploc, 0}, {ploc, 1200}});
  assert(!st.n && board.panel != stillBusy);
  wake(start + 500, -1);
  assert(!st.n);  // both still on the relay
  board.events = "[" + meeting(0, 110) + "," + meeting(600) + "]";
  wake(start + 520, ploc, {{ploc, 0}});
  assert(st.n == 2);  // same start with a new key, same key with a new start
  expectAlarm(start + 540);

  init("[" + meeting(0) + "," + meeting(1800, 62) + "]");
  wake(start + 1741);  // the second meeting's one-minute reminder
  assert(board.tones == std::vector<int>{reminderFrames});
  wake(start + 1798, ploc, {{ploc, 0}, {plic, 550}, {plic, 1150}, {ploc, 1900, 200}});
  assert(st.n == 2 && !board.flash.count("ended"));
  assert(board.tones == std::vector<int>{meetingFrames});
  expectAlarm(start + 2100);
  puts("PASS  overlapping meetings, rescheduling and a confirmation across a meeting boundary");
}

static void fullHistory() {
  init("[" + meeting(0) + "]", 0);
  for (int i = 0; i < MAX_EVENTS + 2; i++) {
    const int offset = i * 1800;
    board.events = "[" + meeting(offset) + "]";
    wake(start + offset + 1, -1);
    assert(st.n == 1);
    wake(start + offset + 300, ploc, {{ploc, 0}, {ploc, 1200}});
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
  wake(start + 1, ploc, {{ploc, 0}});
  assert(board.tones.empty() && board.connections == 2 && board.ms < 2000);

  init("[" + meeting(0) + "]");
  st.lastUpdateCheck = 0;
  board.updates = 0;
  st.nextSyncAt = start - 630;
  wake(st.nextSyncAt);
  st.nextSyncAt = start - 59;
  wake(st.nextSyncAt);
  assert(board.updates == 0 && board.tones == std::vector<int>{reminderFrames});
  puts("PASS  failed sync, silent reminders, ignored meetings and postponing automatic updates");
}

static void privacyAndControls() {
  init("[" + meeting(0) + "]");
  for (uint8_t lang = 0; lang < LANG_COUNT; lang++) {
    cfg.lang = lang;
    saveSettings();
    wake(start + 300 + 10 * lang, ploc, {{ploc, 0}, {plic, 1100}, {ploc, 1700}});
    assert(board.frames.size() == 3 && st.n == 1);
    capture("confirm-" + std::to_string(lang), board.frames.front());
    capture("cancel-" + std::to_string(lang), board.frames.at(1));
  }
  cfg.lang = LANG_PT;
  cfg.showTitles = false;
  saveSettings();
  wake(start + 370, ploc, {{ploc, 0}, {plic, 1100}, {ploc, 1700}});
  const auto hidden = board.frames.front();
  capture("private", hidden);
  strcpy(st.ev[0].t, "Private");
  wake(start + 375, ploc, {{ploc, 0}, {plic, 1100}, {ploc, 1700}});
  assert(board.frames.front() == hidden);
  // An old Door sign badge hid titles even if the saved switch was on.
  auto &saved = board.flash.at("cfg");
  saved.at(12) = 2;
  saved.at(5) = 1;
  strcpy(st.ev[0].t, "Still private");
  wake(start + 380, ploc, {{ploc, 0}, {plic, 1100}, {ploc, 1700}});
  assert(board.frames.front() == hidden && !cfg.showTitles);
  cfg.showTitles = true;
  saveSettings();
  wake(start + 385, ploc, {{ploc, 0}, {plic, 1100}, {ploc, 1700}});
  assert(board.frames.front() != hidden && cfg.showTitles);
  wake(start + 390, plic, {{plic, 0, 1400}});
  assert(board.ms >= MAINTENANCE_S * 1000 && st.n == 1 && !board.flash.count("ended"));
  board.adc = 1600;
  wake(start + 490, ploc, {{ploc, 0}, {ploc, 1200}});
  assert(!(board.wakeSources & (1ULL << alarm)) && !board.flash.count("ended"));
  puts("PASS  all six languages, hidden titles after migration, held Ploc and critical battery");
}

// Screens that used to end in a dead end, a clipped line or a missing hint.
static void plainScreens() {
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    const auto suffix = "-" + std::to_string(lang);
    init("[" + meeting(0) + "]");
    cfg.lang = lang;
    saveSettings();
    board.online = false;
    wake(start - 1150, -1);
    capture("no-data" + suffix, board.panel);
    board.online = true;
    wake(start - 1140, ploc, {{ploc, 0}});
    st.boots = 99999;  // the longest line in Info
    Buttons b;
    b.down(4); b.select(); b.back(); b.back();
    wake(start - 1100, plic, b.presses);
    capture("info" + suffix, board.frames.at(5));
    // The first Ploc tap leaves the empty list, the next one opens it again.
    b = {};
    b.select(); b.select(); b.select(); b.back(); b.back();
    wake(start + 40000, plic, b.presses);
    capture("no-meetings" + suffix, board.frames.at(1));
    assert(board.frames.at(0) != board.frames.at(1) && board.frames.at(2) == board.frames.at(0));
    assert(board.frames.at(3) == board.frames.at(1));
    b = {};
    b.settings(); b.down(); b.select(); b.down(3); b.select(); b.select(); b.back(); b.back(); b.back();
    wake(start + 40200, plic, b.presses);
    capture("choices-cleared" + suffix, board.frames.at(9));
    b = {};
    b.down(3); b.select(); b.back(); b.back();
    wake(start + 40400, plic, b.presses);
    capture("updates-rows" + suffix, board.frames.at(4));

    // Either button leaves USB mode. The hold that opened it does not, and
    // a badge nobody touches still sleeps after a minute.
    for (int pin : {ploc, plic}) {
      wake(start + 41000 + pin, plic, {{plic, 0, 3000}, {pin, 9000}});
      assert(board.ms >= 9000 && board.ms < 20000);
      capture("usb-mode" + suffix, board.frames.at(0));
    }
    wake(start + 42000, plic, {{plic, 0, 1400}});
    assert(board.ms >= MAINTENANCE_S * 1000);
  }
  puts("PASS  empty meetings, whole Info lines, cleared choices, Updates rows and leaving USB mode in six languages");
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
  b.down(3); b.select();  // Updates in the main menu
  b.down(); b.select(); b.select();     // Check now, Install
  try {
    wake(start - 1050, plic, b.presses);
    assert(false && "install did not restart");
  } catch (const sim::Restart &) {}
  assert(sim::ota.download == base + "download/v9.8.7/firmware.bin");
  assert(board.flash.count("pending") && board.connections == 2);
  puts("PASS  actual buttons through Updates, Check now and Install to a simulated OTA restart");
}

#include "weather_cases.h"
#include "agenda_cases.h"
#include "sync_cases.h"
#include "update_cases.h"
#include "telemetry_cases.h"
#include "wifi_cases.h"

// Settings > Screen & sound > Test screen. The mock keeps the ink of every
// pixel, so check how far the patches got rather than their drawing.
static void panelTest() {
  init("[" + meeting(0) + "]");
  const Frame sleeping = board.panel;
  const auto ink = [](int x, int y) { return board.levels.at((25 * y + x / 8) * 8 + 7 - x % 8); };
  const auto picture = [&](const std::string &name) {
    if (!output) return;
    std::ofstream image(std::string(output) + "/" + name + ".pgm", std::ios::binary);
    image << "P5\n200 200\n8\n";
    for (int y = 0; y < 200; ++y) for (int x = 0; x < 200; ++x) image.put(ink(x, y));
  };
  Buttons b;
  b.settings(); b.down(4); b.select(); b.down(6); b.select();
  const auto choice = b;  // real screens or ink
  b.down(); b.select();
  const auto opened = b;
  b.select();
  b.t += 3500; b.presses.push_back({plic, b.t}); b.t += 1500;  // stop during the first greys
  b.back(4);
  wake(start - 1100, plic, b.presses);
  assert(board.rawScans == 13 && sameAboveTimeline(board.panel, sleeping));
  for (int i = 0; i < 12; ++i) {
    static constexpr int left[] = {8, 6, 4, 2, 0, 0, 0, 0, 0, 0, 0, 0};
    assert(ink(20 + i % 4 * 48, 60 + i / 4 * 54) == left[i]);
  }
  picture("panel-test-1");
  board.rawScans = 0;
  b = opened;
  b.select();
  b.t = 80000;
  b.select(); b.back(4);
  wake(start - 900, plic, b.presses);
  assert(board.rawScans == 3 * 13 + 24 + 192 + 9 && sameAboveTimeline(board.panel, sleeping));
  assert(ink(8, 40) == 4 && ink(9, 40) == 8 && ink(160, 60) == 4 && ink(160, 110) == 0 && ink(160, 160) == 0);
  picture("panel-test-6");
  board.rawScans = 0;
  b = opened;
  b.down();  // Plic leaves the instructions
  b.back(4);
  wake(start - 800, plic, b.presses);
  assert(!board.rawScans && sameAboveTimeline(board.panel, sleeping));

  // The real screens. Whatever stays up for a while goes out with the time it
  // stays, which is what test/panel_video.py looks for in a video.
  b = choice;
  b.select(); b.select();
  b.t = 80000;
  b.select(); b.back(4);
  const Settings settings = cfg;
  wake(start - 780, plic, b.presses);
  assert(board.rawScans == 1 && cfg.motion == settings.motion && cfg.weatherEnabled == settings.weatherEnabled);
  std::ofstream list;
  if (output) list.open(std::string(output) + "/tour.txt");
  int shown = 0;
  bool touring = false;
  for (size_t i = 0; i + 1 < board.frames.size(); ++i) {
    const Frame &f = board.frames[i];
    const uint32_t ms = board.shownAt[i + 1] - board.shownAt[i];
    touring |= !lit(f, 5, 5) && !lit(f, 5, 195) && !lit(f, 195, 195) && !lit(f, 195, 5);  // the marks
    if (!touring || ms < 1400) continue;
    const std::string name = "tour-" + std::to_string(shown++);
    capture(name, f);
    if (output) list << name << ' ' << board.shownAt[i] << ' ' << ms << '\n';
  }
  list.close();
  assert(sameAboveTimeline(board.panel, sleeping));
  board.rawScans = 0;
  b = choice;
  b.select(); b.select();
  b.t += 20000; b.down();  // stop in the middle of the menu
  b.back(4);
  wake(start - 760, plic, b.presses);
  assert(sameAboveTimeline(board.panel, sleeping));
  puts("PASS  screen test for a camera, its greys, stopping halfway and leaving before it starts");
}

int main(int argc, char **argv) {
  output = argc > 1 ? argv[1] : nullptr;
  if (argc > 2 && !strcmp(argv[2], "en")) sampleLanguage = LANG_EN;
  if (argc > 3) {
    sim::trace = fopen(argv[3], "wb");
    assert(sim::trace);
  }
  for (auto motion : {Motion::Off, Motion::On}) carousel(motion);
  puts("PASS  both carousels, wraparound, 3D drop, still mode, stationary battery, pixel pulses and HOLD");
  dropGhosting();
  buttonDrops();
  menuTraces();
  knownPictures();
  motionSettings();
  plocBurst();
  batterySince();
  rapidMenuTaps();
  motionUpgrade();
  menuStart();
  menuAndUpgrade();
  menuVersion();
  batterySettings();
  bootFeedback();
  menuOpening();
  powerDuringSync();
  reminders();
  countdownOptions();
  reminderBalloon();
  tones();
  previewControls(Chime::Reminder);
  previewControls(Chime::Meeting);
  puts("PASS  silent scrolling, preview stop with either button, saved ringtone and mute for both alerts");
  earlyFinish();
  endMenu();
  petMoods();
  quintalScenes();
  weatherScenes();
  weatherTest::schedule();
  weatherTest::locations();
  weatherTest::cancelPortal();
  weatherTest::outages();
  agendaTest::evening();
  agendaTest::shortMeetings();
  agendaTest::history();
  agendaTest::titlesAndMidnight();
  agendaTest::inactiveHours();
  agendaTest::sleepyBoot();
  agendaTest::browserDemo();
  syncTest::scenes();
  syncTest::costumes();
  syncTest::moods();
  syncTest::meetingInProgress();
  syncTest::everyDrawing();
  syncTest::reminderDuringRest();
  syncTest::forecastSunset();
  syncTest::crossesPeriods();
  overlapping();
  fullHistory();
  syncAndSound();
  privacyAndControls();
  plainScreens();
  otaRename();
  updateTest::manual();
  updateTest::interruptions();
  updateTest::confirmation();
  updateTest::menuAndStatus();
  updateTest::whatsNew();
  updateTest::automatic();
  updateTest::probation();
  telemetryTest::consent();
  telemetryTest::daily();
  telemetryTest::waits();
  telemetryTest::privacy();
  telemetryTest::menu();
  menuUpdate();
  panelTest();
  wifiTest::hint();
  wifiTest::phone();
  wifiTest::rejoin();
  wifiTest::menu();
  wifiTest::firstSetup();
  wifiTest::languages();
  if (sim::trace && fclose(sim::trace)) return EXIT_FAILURE;
  printf("PASS  %zu motion scans including HOLD match the GFX buffer and stay on target after landing\n",
         sim::checkedScans);
  return 0;
}
