#pragma once
// Shared types and functions between main.cpp (core), ui.cpp (screens) and menu.cpp.
#include <Arduino.h>
#include <functional>
#include "config.h"
#include "i18n.h"
#include "reminders.h"
#include "weather.h"
#include "telemetry.h"

#define LOG(...) Serial.printf(__VA_ARGS__)

// ---------------------------------------------------------------- data
constexpr int MAX_EVENTS = 48;

struct Event {
  uint32_t s, e;  // UTC seconds
  uint32_t k;     // series key (same for every occurrence of a recurring meeting)
  uint8_t g;      // other guests
  uint8_t f;      // 1 = "Show as: Free"
  char t[41];
};

// Survives deep sleep (RTC memory); reset on power loss.
// One battery reading, saved at a wake that was happening anyway.
struct BattPoint {
  uint32_t t;   // unix seconds
  int8_t pct;
  uint8_t usb;  // on a computer's USB (charging)
};
constexpr int MAX_BATT_POINTS = 96;

// Battery history, oldest first. In memory that also survives the restart after a
// firmware update (checked with a checksum, since a power loss leaves garbage).
struct BattLog {
  uint32_t magic;
  uint8_t n;
  BattPoint p[MAX_BATT_POINTS];
  uint32_t sum;
};
extern BattLog hist;

struct State {
  uint32_t magic;
  uint32_t boots;
  uint8_t n;
  // Reconstruct the exact status shown before deep sleep. These occupy the
  // three padding bytes before ev, preserving the RTC layout across updates.
  uint8_t shownSecond;
  uint16_t shownMinute;  // UTC minute of day
  Event ev[MAX_EVENTS];
  int16_t tz;           // minutes east of UTC
  uint32_t lastSyncOk;  // 0 = never
  uint32_t nextSyncAt;
  uint8_t fails;
  char lastErr[64];
  uint32_t shownHash;
  bool wifiCached;
  uint8_t bssid[6];
  uint8_t looseInk;  // the panel shows a full refresh, see seatInk. Fills a padding byte.
  int32_t channel;
  uint8_t netIdx;  // saved network used last time
  int8_t lastBatt; // last battery % shown (-1 = none), to hide noise on battery
  int8_t battRefPct;   // charge at battRefT
  uint32_t chimedFor;  // meeting (key ^ start) the chime last played for
  uint32_t lastReminderAt;  // UTC time of the last pre-meeting reminder
  uint32_t battRefT;   // on battery since (0 = on the cable or unknown)
  uint32_t plugSince;  // on the cable since (0 = on battery), for battery calibration
  uint32_t lastUpdateCheck;  // last release check for the daily automatic cooldown
};
// The retained battery log follows State in RTC memory. Keep its v1.1.0 address on OTA.
static_assert(offsetof(State, ev) == 12 && sizeof(State) == 2820, "Check RTC layout before changing State");
extern State st;

// Saved Wi-Fi networks (networks.cpp), kept in flash.
struct WifiNet {
  char ssid[33];
  char pass[65];
};
constexpr int MAX_NETS = 6;
void loadNetworks();
int netCount();
const WifiNet &netAt(int i);
void addNet(const char *ssid, const char *pass);
void forgetNet(int i);
const char *calendarUrl();  // nullptr if not set
bool hasCalendar();
void setCalendarUrl(const char *url);
bool connectWifi();
bool joinNet(int i, uint32_t timeoutMs, int32_t channel = 0, const uint8_t *bssid = nullptr);  // sets lastErr if it fails
bool wifiDown();  // nothing set up yet, or the last sync could not join a network (main.cpp)
void wifiOff();

// Phone setup (portal.cpp): badge hotspot + QR code + web page.
enum class SetupResult { Saved, Cancelled, TimedOut, NotJoined };
// Rejoin uses a saved network instead if one is back in range. Retry follows
// NotJoined and lets the phone return to the same hotspot.
enum class SetupStart { New, Rejoin, Retry };
SetupResult runWifiSetup(SetupStart start);
SetupResult runCitySetup(String &query);

enum class Chime { Meeting, Reminder };
// Every sound is the same for both alerts. Saved as a byte: append new sounds.
// Older firmware plays its default instead.
enum class Ringtone : uint8_t { Drops, Call, Pulse, Plink, Chirp, Birdsong, PlicPloc, Hello, Serenade, Count };
// Up to v1.18, Short, Chirp and Birdsong hid a second sound for a meeting start.
// The byte saved for that alert keeps its meaning, so it trades places with the
// sound's new entry on the way in and out of flash.
constexpr Ringtone savedStart(Ringtone tone) {
  const int i = (int)tone, plink = (int)Ringtone::Plink, plicPloc = (int)Ringtone::PlicPloc;
  return i < plink || i >= (int)Ringtone::Count ? tone : (Ringtone)(i < plicPloc ? i + 3 : i - 3);
}
// Retain the saved byte values for devices upgrading or rolling back.
enum class Motion : uint8_t { Off = 2, On = 3 };
enum class BatteryDisplay : uint8_t { Both, Percent, Icon, Count };

// Saved in flash (NVS): survives power loss and reflashing.
struct Settings {
  uint8_t version = 1;
  uint8_t syncMin = 30;
  uint8_t workStart = 8, workEnd = 19;  // v1.8 and older, kept for migration and rollback
  bool weekends = false;    // keep syncing on Sat/Sun
  bool showTitles = true;   // meeting title on the badge
  bool alertNew = true;     // default for meetings you haven't chosen
  bool alertSolo = true;    // events with no other guests
  bool alertFree = false;   // events marked "Show as: Free"
  bool chime = true;        // sound when a meeting starts
  uint8_t lang = LANG_EN;   // screen language (i18n.h)
  bool autoUpdate = true;   // check GitHub for new firmware once a day
  uint8_t legacyTheme = 1;  // reserved at offset 12, Tintinha on older firmware
  ReminderSettings reminders;
  // New fields go at the end: older saved settings load into the fields they had.
  Ringtone reminderTone = Ringtone::Drops;
  Ringtone meetingTone = Ringtone::Call;
  bool countdown = true;
  Motion motion = Motion::Off;  // rapid e-paper scans are opt-in
  BatteryDisplay batteryDisplay = BatteryDisplay::Both;
  uint8_t weatherEnabled = 0;  // only an explicit 1 opts into location lookup
};
extern Settings cfg;

// Stored separately so an OTA rollback can still read the v1.8 settings.
struct InactiveHours {
  uint16_t from = 23 * 60, until = 7 * 60;  // local minutes, end excluded
  bool contains(unsigned minute) const {
    return from > until ? minute >= from || minute < until : minute >= from && minute < until;
  }
};
extern InactiveHours inactive;

void playChime(Chime kind = Chime::Meeting);
unsigned chimeDurationMs(Ringtone tone);

// ota.cpp: firmware updates from GitHub Releases
const char *fwVersion();
void otaBootCheck();
void otaMarkGood();
bool otaLatest(char *out, size_t n, int timeoutMs = 10000);  // needs Wi-Fi
bool otaIsNewer(const char *latest);
// What changed after the installed version, in the badge's language. Newest first.
struct News {
  static constexpr int MAX = 4;
  char lines[MAX][80];
  int shown = 0, total = 0;
};
bool otaNews(const char *version, News &news);  // needs Wi-Fi, from the release's news file
bool otaIsBad(const char *version);    // installed before and rolled back
bool otaOnProbation();                 // new firmware that a crash would still undo
bool otaInstall(const char *version, void (*progress)(int pct));  // restarts on success
void drawUpdating(const char *version, int pct);  // ui.cpp
void drawUpdateFailed();
void drawBatteryChart();
void batteryLife(char *out, size_t n, int pct);
float batteryDrain(int pct);  // percent per day on battery, 0 = not measured yet

// ---------------------------------------------------------------- core (main.cpp)
bool eventAlerts(const Event &e);
bool hasChoice(uint32_t key);
void setChoice(uint32_t key, bool on);
void clearChoices();
void saveSettings();
uint32_t menuAlertDelayMs();
void utf8Trim(char *s);
const char *eventTitle(const Event &e);  // "(no title)" in the current language when empty
void setErr(const char *fmt, ...);
uint32_t rtcNow();  // current UTC, 0 if unknown
float batteryVolts();
int batteryPercent(float v);  // -1 = no battery
void batteryCalInfo(float &full, float &empty);  // learned scale, volts
void fmtTime(uint32_t utc, char *out, size_t n);
const char *dayLabel(uint32_t utc, uint32_t now);  // "", "Tomorrow" or weekday
const char *weekday(uint32_t utc);

// ---------------------------------------------------------------- screens (ui.cpp)
enum class Screen : uint8_t { Free, Busy, NoData, Critical, Maintenance, Confirm };

struct Confirmation {
  Str title, question;
  const char *detail;
  const char *extra = nullptr;
  Str accept = S_OK;
  bool keepWifi = false;
  Str refuse = S_CANCEL;
  bool pictured = false;  // Tintinha asks: the question goes in her speech bubble
  uint16_t seconds = CONFIRM_S;  // how long to wait for an answer
  const News *news = nullptr;    // takes the place of the question
};
enum class Answer { Confirm, Cancel, Timeout };

// Tintinha, the ink-drop pet: her mood follows the calendar, battery and Wi-Fi.
enum class Mood : uint8_t { Normal, Happy, Party, Sleep, Focus, Tired, Sick, Hungry, Eating, Holiday };
enum Costume : uint8_t {
  C_NONE, C_PARTY, C_XMAS, C_MASK, C_BUNNY, C_FLAG, C_HARDHAT, C_BALLOON, C_FLOWER, C_SUNGLASSES, C_CROWN, C_LANTERN
};
struct Holiday {
  const char *name = nullptr;  // in the country's language
  Costume costume = C_NONE;
};
bool holidayOn(int32_t localDay, Holiday &out);  // holidays.cpp: country = cfg.lang

struct View {
  Screen screen;
  const Event *cur = nullptr, *next = nullptr;
  bool stale = false, lowBatt = false;
  bool wifiDown = false;  // and Ploc opens the Wi-Fi setup
  int battPct = -1;
  uint32_t now = 0;
  Mood mood = Mood::Normal;
  Holiday holiday{};
  ReminderPlan reminders{};
  const Confirmation *dialog = nullptr;  // only while a confirmation is open
  int choice = 0;
  weather::Conditions conditions{};
  weather::Period period = weather::Period::Morning;

  bool duringRest() const {
    return inactive.contains((now + st.tz * 60) % 86400 / 60);
  }

  // The full calendar remains available to alerts, OTA and the Meetings list.
  // One decision controls the status, details and timeline together.
  const Event *featured() const {
    if (cur) return cur;
    return next && next->s > now && next->s - now <= AGENDA_AHEAD_S &&
           !*dayLabel(next->s, now) ? next : nullptr;
  }
};

uint32_t viewHash(const View &v);
void render(const View &v);  // full refresh, or a partial if this wake already drew something
// Flash-free update from what the panel shows now (`from`) to `to`: only changed pixels.
void renderSwap(const View &from, bool fromSyncing, const View &to, bool toSyncing);
void renderSyncStart(const View *from, const View &v);
void showPrompt(const View &v, const View *from, bool syncing);

// Menu drawing (panel stays powered between frames, partial refresh).
struct Row {
  char text[96];   // UTF-8
  char value[24];
  int8_t check = -1;  // -1 none, 0 unchecked, 1 checked
};
struct MenuItem {
  Str label;
  const char *value = nullptr;
};
void epdOn();
void epdOff();
bool openMenuDisplay(const View *from, bool syncing);  // true: `from` is still on the panel
void closeMenuDisplay();  // inks the panel, render() must follow
void drawList(const char *title, const Row *rows, int n, int cursor, bool full);
void drawCarousel(const char *footer, const MenuItem *items, int n, int cursor, bool full, int step);
void plocMenu(Str label);  // the selected drop bursts, before the screen it opens
void drawLines(const char *title, const char *const *lines, int n, bool full);
void drawQrScreen(const char *title, const char *qrText, const char *const *lines, int n, bool full);

// Tintinha on the phone setup page: one of her drawings, 1 = ink, rows padded to a byte.
enum class PhoneScene : uint8_t { Wifi, Password, Calendar, City, Trouble, Thanks };
struct Drawing {
  const uint8_t *bits;
  int width, height;
};
Drawing phoneDrawing(PhoneScene scene);

// Battery reading in the upper-right corner (-1 = USB, no battery).
extern int uiBattPct;
extern bool uiCharging;  // USB connected to a computer (charging)
extern bool uiSyncing;   // sync takes priority in the speech bubble
extern bool &uiKnown;    // the frame buffer is what the panel shows, until deep sleep
extern bool uiTapped;    // this sync answers a tap, so show what the buttons do
bool testPanel(bool (*cancelled)());  // patches for a camera, paneltest.h
bool tourPanel(bool (*cancelled)());  // the real screens for a camera, paneltour.h
void hideMenuKeys();     // slide the button icons off a menu screen

// ---------------------------------------------------------------- menu (menu.cpp)
// `from`: what the panel shows, if known. The menu then opens without a flash.
// Returns true if it brought Wi-Fi back, so a sync should follow.
bool runMenu(const View *from, bool syncing = false);
bool runWifiShortcut(const View *from);  // the same, straight to the Wi-Fi setup
bool pollMenuPress();
void waitRelease();
Answer askConfirmation(View &prompt, const View *from = nullptr, bool syncing = false, uint32_t until = 0);
// Called with Wi-Fi connected. A non-null status means a manual sync from sleep.
bool offerInstall(const char *latest, const View *status = nullptr);
