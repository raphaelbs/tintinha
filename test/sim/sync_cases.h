// Included by scenarios.cpp. The calendar drawing for every scene, through real wakes.
#pragma once
namespace syncTest {
using agendaTest::at;
using quintal::Sprite;

struct Art { const char *name; const Sprite *sprite; };
#define ART(name) {#name, &quintal::name}
#define SKIES(prefix, offline) {ART(offline), ART(prefix##_clear), ART(prefix##_partly_cloudy), ART(prefix##_cloudy), \
                                ART(prefix##_fog), ART(prefix##_drizzle), ART(prefix##_rain), ART(prefix##_storm), \
                                ART(prefix##_snow), ART(prefix##_wind)}
// Normal, Happy and Sleep. Morning, afternoon and night.
static const Art scenery[3][3][10] = {
  {SKIES(morning, breakfast), SKIES(afternoon, afternoon_unknown), SKIES(night, night_unknown)},
  {SKIES(happy_morning, happy_morning_unknown), SKIES(happy_afternoon, happy), SKIES(happy_night, happy_night_unknown)},
  {SKIES(sleep_morning, sleep_morning_unknown), SKIES(sleep_afternoon, sleep_afternoon_unknown), SKIES(sleep_night, sleep)}
};
static const Art noWeather[] = {ART(idle), ART(happy), ART(sleep)};
static const Art outfits[] = {
  {}, ART(holiday_party), ART(holiday_xmas), ART(holiday_mask), ART(holiday_bunny), ART(holiday_flag),
  ART(holiday_hardhat), ART(holiday_balloon), ART(holiday_flower), ART(holiday_sunglasses), ART(holiday_crown),
  ART(holiday_lantern)
};
static_assert(sizeof outfits / sizeof *outfits == C_LANTERN + 1);
static const Art friday = ART(friday), hungry = ART(hungry), charging = ART(charging), sick = ART(sick),
                 focused = ART(focused), tired = ART(tired);
#undef SKIES
#undef ART
static std::set<const Sprite *> seen;

// A cold ploc fetches the calendar, its time zone and the forecast.
// The simulated sun sets nine hours after the start of the forecast.
static void prepare(const String &events, bool weather = false, std::vector<int> sky = {0, 61, 61, 3, 3, 3, 2, 2, 2, 0},
                    int hour = 9) {
  init("[" + meeting(0) + "]");
  board.events = events;
  weatherTest::prepare();
  board.forecast = weatherTest::forecast(at(hour), sky);
  cfg.weatherEnabled = weather;
  cfg.motion = Motion::On;
  saveSettings();
  wake(at(hour, 41), -1);
  assert(weather == weather::at(start).known());
}

static void setMotion(Motion motion) {
  cfg.motion = motion;
  saveSettings();
}

// Tap Ploc with this drawing on the panel. Its twin has to be there when the
// radio starts, and the panel must be back to normal once the sync ends.
static void checkTap(uint32_t now, const Art &art, bool featured, const std::string &suffix = "") {
  wake(now);
  const Frame idle = board.panel;
  const bool resting = inactive.contains((now + st.tz * 60) % 86400 / 60), asleep = art.name == strstr(art.name, "sleep");
  const int top = featured ? 5 : 20;
  wake(now + 5, ploc, {{ploc, 0}});
  const Frame &syncing = atWifiStart;
  assert(!uiSyncing && !board.fullRefreshes && board.tones.empty() && board.panel == idle);
  if (!showsPair(idle, syncing, *art.sprite, featured)) {
    fprintf(stderr, "FAIL  %s.pbm and its sync twin should have been on the panel\n", art.name);
    abort();
  }
  checkSyncChange(idle, syncing, featured);
  assert(lit(syncing, 5, top + 12) == asleep);  // outlined "...?" or the solid bubble
  if (cfg.motion == Motion::On && !resting) {
    assert(board.holds.size() == 1 && board.frames.size() == 2 + CLEAN_FRAMES);
    checkSyncDrive(idle, syncing, top);
  } else {
    // Ordinary partial updates. The first already has the whole picture.
    assert(board.holds.empty() && board.frames.size() == (resting ? 2 : 3) + CLEAN_FRAMES);
    assert(sameAroundIcon(board.frames.front(), syncing, top));
  }
  if (seen.insert(art.sprite).second || !suffix.empty())
    capture(std::string("sync-scene-") + art.name + suffix, syncing);
}

// Every mood that follows the time of day, in every period and weather,
// without a forecast and with Weather off, with and without the agenda.
static void scenes() {
  constexpr int skies[] = {-1, 0, 2, 3, 45, 51, 61, 95, 71, 1};  // WMO codes in weather::Sky order
  constexpr int hours[] = {9, 14, 19};
  const struct { int mood; bool featured; int ahead; } days[] = {
    {0, true, 50}, {1, true, 180}, {1, false, 0}, {2, true, 50}, {2, false, 0}
  };
  int taps = 0;
  for (int k = 0; k <= 10; ++k) {
    for (const auto &[mood, featured, ahead] : days) {
      String events = "[";
      if (featured)
        for (int hour : hours) events += (hour > 9 ? "," : "") + meeting(at(hour, 45 + ahead) - start, hour);
      prepare(events + "]", k > 0 && k < 10, {k < 10 ? skies[k] : 0});
      if (!k) cfg.weatherEnabled = true, board.weatherCode = 503;
      if (mood == 2) inactive = {0, 1439};
      for (const auto motion : {Motion::On, Motion::Off}) {
        setMotion(motion);
        for (int p = 0; p < 3; ++p, ++taps)
          checkTap(at(hours[p], 45), k < 10 ? scenery[mood][p][k] : noWeather[mood], featured);
      }
    }
  }
  printf("PASS  calendar twin of every daily scene, %d taps by mood, period, weather, agenda and animation setting\n", taps);
}

static void checkFlag(const Frame &idle, const Frame &syncing, bool featured) {
  const auto &art = quintal::holiday_flag;
  const auto area = artwork(featured);
  int ink = 0;
  for (int j = 10; j < 50; ++j)
    for (int i = 58; i < 116; ++i) {
      // Nothing of the drawing may sit where the flag is painted.
      for (const auto *bits : {art.bits, art.sync->bits})
        assert(!(bits[(art.width + 7) / 8 * j + i / 8] & (128 >> (i % 8))));
      const int x = area.x + i, y = area.y + 58 - art.height / 2 + j;
      assert(lit(idle, x, y) == lit(syncing, x, y));
      ink += !lit(syncing, x, y);
    }
  assert(ink > 200);
}

// A year of real holidays: each costume once, and the flag of every country.
static void costumes() {
  int flags = 0;
  std::set<int> worn;
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    prepare("[]");
    cfg.lang = lang;
    saveSettings();
    bool flag = false;
    for (int day = 0; day < 365; ++day) {
      const uint32_t now = at(24 * day + 10);
      Holiday holiday;
      cfg.lang = lang;
      if (!holidayOn((now + st.tz * 60) / 86400, holiday)) continue;
      const auto costume = holiday.costume;
      if (costume == C_FLAG ? flag : !worn.insert(costume).second) continue;
      for (const bool featured : {false, true}) {
        board.events = featured ? "[" + meeting(now + 3600 - start) + "]" : String("[]");
        wake(now - 60, ploc, {{ploc, 0}});
        const Art &art = outfits[costume];
        checkTap(now, art, featured, costume == C_FLAG && !featured ? "-" + std::to_string(lang) : "");
        if (costume == C_FLAG) checkFlag(board.panel, atWifiStart, featured);
      }
      if (costume == C_FLAG) flag = true, ++flags;
    }
  }
  assert(worn.size() == C_LANTERN - 1 && flags == LANG_COUNT);
  puts("PASS  calendar twin of all eleven costumes, with the six flags still in place");
}

static void moods() {
  constexpr int day = 18 * 24;  // Friday, January 8
  for (const bool featured : {false, true}) {
    prepare(featured ? "[" + meeting(at(day + 17) - start, 1) + "," + meeting(at(day + 22, 50) - start, 2) + "]" : "[]");
    checkTap(at(day + 16), friday, featured);
    checkTap(at(day + 22), friday, featured);
    board.adc = 1770;
    checkTap(at(day + 14), hungry, featured);
    board.usb = true;
    checkTap(at(day + 14, 5), charging, featured);

    prepare(featured ? "[" + meeting(at(15) - start) + "]" : "[]");
    cfg.syncMin = 30;
    saveSettings();
    board.calendarCode = 503;  // Ploc opens the setup instead if it was the Wi-Fi
    st.nextSyncAt = at(14);
    wake(at(14));
    checkTap(at(14, 5), sick, featured);
    assert(st.fails > 1);
  }
  puts("PASS  calendar twin on Friday, hungry, charging and sick days");
}

// Ploc asks to finish a current meeting. A scheduled sync is what shows the
// drop here, when the reminder for the next meeting comes due with it.
static void meetingInProgress() {
  for (const auto &art : {focused, tired}) {
    String events = "[";
    if (art.sprite == &quintal::tired) events += meeting(-3600, 31) + "," + meeting(-1800, 32) + ",";
    events += meeting(0, 33) + "," + meeting(1800, 34) + "]";
    prepare(events);
    wake(start + 1);
    wake(start + 1199);
    const Frame before = board.panel;
    cfg.syncMin = 30;
    saveSettings();
    st.nextSyncAt = start + 1201;
    const int connections = board.connections;
    wake(start + 1201);
    assert(board.connections == connections + 1 && !board.fullRefreshes && board.holds.empty());
    assert(board.tones == std::vector<int>{reminderFrames} && board.frames.size() == 2);
    assert(shows(before, *art.sprite) && showsPair(board.panel, atWifiStart, *art.sprite));
    checkSyncChange(board.panel, atWifiStart);  // same minute, now with the reminder
    checkBubbleChange(before, board.panel, true);
    seen.insert(art.sprite);
    capture(std::string("sync-scene-") + art.name, atWifiStart);
  }
  puts("PASS  scheduled sync during a meeting shows the calendar, then the meeting and its reminder");
}

// The tests above reached the whole collection, and no file is a stray copy.
static void everyDrawing() {
  assert(seen.size() == 108);
  std::set<std::string> files;
  for (const auto *art : seen)
    for (const auto *sprite : {art, art->sync})
      files.emplace(reinterpret_cast<const char *>(sprite->bits), (sprite->width + 7) / 8 * sprite->height);
  assert(files.size() == 216);
  puts("PASS  108 scenes and their 108 calendar twins, all different");
}

// A reminder wakes her up during inactive hours. She is out of the hammock,
// so she speaks as usual, and the countdown comes back after the sync.
static void reminderDuringRest() {
  for (const bool weather : {false, true}) {
    prepare("[" + meeting(at(24, 50) - start) + "]", weather);
    wake(at(24, 39));
    assert(shows(board.panel, weather ? quintal::sleep_night_clear : quintal::sleep));
    checkTap(at(24, 42), weather ? scenery[0][2][1] : noWeather[0], true, weather ? "-reminder" : "");
  }
  puts("PASS  reminder during inactive hours, awake with her calendar");
}

// Sunset at 17:00 comes from the forecast.
static void forecastSunset() {
  prepare("[]", true, {0}, 8);
  checkTap(at(16, 59), scenery[1][1][1], false);
  checkTap(at(17), scenery[1][2][1], false);
  board.forecast = weatherTest::forecast(at(17), {0});
  wake(at(17, 10), ploc, {{ploc, 0}});  // a new forecast during the sync, no flash
  assert(!board.fullRefreshes && shows(atWifiStart, *quintal::happy_night_clear.sync, false));
  checkTap(at(18, 30), scenery[1][1][1], false);
  puts("PASS  calendar twin follows the forecast's sunset and a new forecast");
}

// The radio can stay on across a boundary, or bring a new time zone. The
// picture on the panel, not the one for the new hour, has to be removed.
static void crossPeriod(bool weather, bool featured) {
  for (const int hour : {12, 18}) {
    prepare(featured ? "[" + meeting(at(15) - start, 1) + "," + meeting(at(20, 30) - start, 2) + "]" : "[]", weather, {0});
    const uint32_t boundary = at(hour);
    wake(boundary - 600);
    const int before = hour == 12 ? 0 : 1;
    const auto art = [&](int p) { return *(weather ? scenery[1][p][1] : noWeather[1]).sprite; };
    board.networkDelay = 9000;
    wake(boundary - 5, ploc, {{ploc, 0}});
    assert(!board.fullRefreshes);
    assert(shows(atWifiStart, *art(before).sync, featured) && shows(board.panel, art(before + 1), featured));
    const Frame after = board.panel;
    wake(boundary + 6, -1);
    assert(sameAboveTimeline(after, board.panel));
  }
}

static void newTimezone(bool weather) {
  prepare("[]", weather, {0});
  wake(start);
  board.timezone = 330;
  wake(start + 5, ploc, {{ploc, 0}});
  assert(st.tz == 330 && shows(atWifiStart, *(weather ? quintal::happy_morning_clear : quintal::happy).sync, false));
  assert(shows(board.panel, weather ? quintal::happy_afternoon_clear : quintal::happy, false));
}

static void crossesPeriods() {
  for (const bool weather : {true, false}) {
    for (const bool featured : {true, false}) crossPeriod(weather, featured);
    newTimezone(weather);
  }
  puts("PASS  calendar removed after noon, sunset or a new time zone, with or without weather and an agenda");
}
}  // namespace syncTest
