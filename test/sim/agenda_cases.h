// Use the real relay parser, wake scheduling and display. The time-lapse
// frames in the README come from the same transitions checked here.
#pragma once
namespace agendaTest {
constexpr uint32_t day = start - 10 * 3600;  // local midnight, Monday
constexpr uint32_t at(int hour, int minute = 0) {
  return day + hour * 3600 + minute * 60;
}

static bool hasPin() {
  return !lit(board.panel, 46, 164) && !lit(board.panel, 41, 170) &&
         !lit(board.panel, 51, 170) && !lit(board.panel, 46, 175);
}

static void withWeather() {
  weatherTest::prepare();
  board.forecast = weatherTest::forecast(weatherTest::firstHour, {0, 61, 61, 3, 3, 3, 2, 2, 2, 0});
  cfg.weatherEnabled = 1;
  cfg.motion = Motion::On;
  saveSettings();
  wake(start - 1150, boot, {{boot, 0}});
  assert(board.weatherRequests.size() == 2 && board.connections == 2);
}

// The Pages browser test compares every pixel and the reminder PCM to this
// independent host run. Local civil time is the same in both test timezones.
static void browserDemo() {
  init("[" + meeting(0, 11, 900) + "," +
       meeting(1800, 12, 900, sampleLanguage == LANG_EN ? "Design sync" : "Alinhamento de design") + "]");
  withWeather();
  wake(at(9, 45));
  capture("browser-morning", board.panel);
  expectAlarm(at(9, 50));
  wake(at(9, 50));
  assert(board.connections == 2 && board.tones == std::vector<int>{reminderFrames});
  capture("browser-reminder", board.panel);
  captureSound("browser-reminder");
}

static void evening() {
  // Today's last meeting is at 20:30. Tomorrow's is only 20 min after midnight.
  init("[" + meeting(at(20, 30) - start, 1, 1800, sampleLanguage == LANG_EN ?
                     "Team catch-up" : "Conversa com a equipe") + "," + meeting(at(24, 20) - start, 2) + "]");
  withWeather();
  wake(at(12, 30));
  assert(!hasPin());
  wake(at(16, 29));
  assert(!hasPin());
  expectAlarm(at(16, 30));
  capture("evening-free", board.panel);

  // Every five-minute tick is a partial update, including a change of
  // weather and the switch to the shorter-break illustration.
  for (int minutes = 240; minutes >= 10; minutes -= 5) {
    const auto when = at(20, 30) - minutes * 60;
    wake(when + 1);
    assert(hasPin() && board.fullRefreshes == 0 && board.frames.size() == 1);
    assert(lit(board.panel, 194, 180) == (minutes <= 210));  // clipped right edge
    assert(board.connections == 2 && board.weatherRequests.size() == 2);
    if (minutes > 10) {
      assert(board.tones.empty());
      expectAlarm(when + 300);
    }
    capture("evening-" + std::to_string(minutes), board.panel);
  }
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(at(20, 21));
  wake(at(20, 29));
  assert(board.tones == std::vector<int>{reminderFrames});
  expectAlarm(at(20, 30));
  wake(at(20, 30));
  assert(hasPin() && board.tones == std::vector<int>{meetingFrames});
  expectAlarm(at(20, 35));
  wake(at(20, 59));
  expectAlarm(at(21));
  wake(at(21));
  assert(!hasPin() && board.tones.empty());
  const auto free = board.panel;
  capture("evening-after", free);
  expectAlarm(at(23));
  wake(at(23));
  assert(!hasPin() && board.panel != free);
  capture("evening-sleep", board.panel);
  expectAlarm(at(24));
  wake(at(24));
  assert(hasPin() && board.tones.empty() && board.connections == 2);
  capture("midnight", board.panel);
  expectAlarm(at(24, 5));
  wake(at(24, 10));
  assert(hasPin() && board.tones == std::vector<int>{reminderFrames});
  capture("midnight-alert", board.panel);
  wake(at(24, 20));
  assert(hasPin() && board.tones == std::vector<int>{meetingFrames});
  puts("PASS  four hours at 16:30, 47 offline timeline steps, overnight sleep, midnight and night alerts");
}

static void shortMeetings() {
  init("[" + meeting(-3600, 10) + "," + meeting(0, 11, 900) + "," +
       meeting(1800, 12, 900, sampleLanguage == LANG_EN ? "Design sync" : "Alinhamento de design") + "]");
  withWeather();
  for (int m = -15; m <= 45; ++m) {
    const bool countdown = (m >= -10 && m < 0) || (m >= 20 && m < 30);
    if (!countdown && m % 5) continue;
    const uint32_t now = start + m * 60;
    wake(now + 1);
    assert(board.connections == (m <= -10 ? 2 : 3) && board.fullRefreshes == 0);
    assert(hasPin() == (m < 45));
    if (m < 45) expectAlarm(now + (countdown ? 60 : 300));
    if (m == 0 || m == 30) assert(board.tones == std::vector<int>{meetingFrames});
    else if (m == -10 || m == -1 || m == 20 || m == 29) assert(board.tones == std::vector<int>{reminderFrames});
    else assert(board.tones.empty());
    capture("morning-" + std::to_string(60 + m), board.panel);
    if (m == -15) {
      // At 09:45 the filled block covers exactly nine pixels [55,64).
      for (int x = 54; x <= 64; ++x) assert(lit(board.panel, x, 177) == (x < 55 || x >= 64));
      assert(!lit(board.panel, 73, 179) && lit(board.panel, 76, 179));  // outline
    }
    if (m == -10) {
      const auto before = board.panel;
      wake(now + 10, boot, {{boot, 0}});
      assert(board.connections == 3 && board.tones.empty() && board.panel == before);
      checkBubbleChange(before, atWifiStart, false, 5, true);
      capture("morning-sync", atWifiStart);
    }
  }
  assert(board.weatherRequests.size() == 2);
  puts("PASS  two 15-minute meetings, nine-pixel block and outline, BOOT priority and return to free");
}

static void history() {
  init("[" + meeting(-3600, 11) + "," + meeting(0, 12) + "," + meeting(2700, 13) + "]");
  wake(start - 900);
  const auto all = board.panel;
  const auto allHash = st.shownHash;
  // The production relay omits the previous meeting. It still belongs on
  // the left of the pin, and repeated syncs must not duplicate it.
  board.events = "[" + meeting(0, 12) + "," + meeting(2700, 13) + "]";
  for (int i = 1; i <= 2; ++i) {
    wake(start - 900 + i, boot, {{boot, 0}});
    assert(st.n == 3 && st.ev[0].k == 11 && st.shownHash == allHash && board.panel == all);
    assert(board.fullRefreshes == 0);
  }
  setChoice(11, false);
  saveSettings();
  wake(start - 895);
  assert(st.shownHash != allHash && board.panel != all && sameAboveTimeline(board.panel, all));
  const auto future = board.panel;
  setChoice(13, false);
  saveSettings();
  wake(start - 890);
  assert(board.panel != future && sameAboveTimeline(board.panel, future));
  cfg.showTitles = false;
  saveSettings();
  wake(start - 885);
  const auto hidden = board.panel;
  const auto privateHash = st.shownHash;
  strcpy(st.ev[1].t, "The new name must stay hidden");
  wake(start - 880);
  assert(st.shownHash == privateHash && board.frames.empty() && board.panel == hidden);
  capture("agenda-private", hidden);
  setChoice(12, false);
  saveSettings();
  wake(start - 875);
  assert(!hasPin());
  // Once the cache fills, never sacrifice a future meeting to history.
  board.events = "[";
  for (int i = 0; i < MAX_EVENTS; ++i)
    board.events += (i ? "," : "") + meeting(60 * i, 100 + i);
  board.events += "]";
  wake(start - 870, boot, {{boot, 0}});
  assert(st.n == MAX_EVENTS && st.ev[0].k == 100 && st.ev[MAX_EVENTS - 1].k == 100 + MAX_EVENTS - 1);
  puts("PASS  history survives sync, hidden titles, ignored meetings and full calendar priority");
}

static void titlesAndMidnight() {
  init("[" + meeting(at(23, 45) - start, 101, 1800) + "]");
  const char *names[] = {
    "Quarterly planning and product design", "Planejamento de produto e design",
    "Revisión del proyecto del trimestre", "Réunion de préparation du lancement",
    "Produktentwicklungsplanungstreffen", "新产品设计和季度计划评审会议"
  };
  static_assert(sizeof names / sizeof *names == LANG_COUNT);
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    cfg.lang = lang;
    strlcpy(st.ev[0].t, names[lang], sizeof st.ev[0].t);
    utf8Trim(st.ev[0].t);
    saveSettings();
    wake(at(23, 44) + lang);
    assert(hasPin());
    const auto title = board.panel;
    capture("agenda-title-" + std::to_string(lang), title);
    for (int y = 134; y < 164; ++y)
      for (int x = 155; x < 161; ++x) assert(lit(title, x, y));
  }
  wake(at(23, 45));
  assert(board.tones == std::vector<int>{meetingFrames} && hasPin());
  wake(at(23, 59));
  expectAlarm(at(24));
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    cfg.lang = lang;
    strlcpy(st.ev[0].t, names[lang], sizeof st.ev[0].t);
    utf8Trim(st.ev[0].t);
    saveSettings();
    wake(at(24) + lang);
    assert(hasPin() && board.tones.empty());
    capture("agenda-busy-" + std::to_string(lang), board.panel);
    expectAlarm(at(24, 5));
  }
  wake(at(24, 15));
  assert(!hasPin() && board.connections == 1);
  puts("PASS  long and unbroken titles in six languages, meeting across local midnight");
}

static void inactiveHours() {
  init("[" + meeting(86400) + "]");
  auto &flash = board.flash;
  static_assert(sizeof(Settings) == 26 && sizeof(InactiveHours) == 4);
  flash.erase("inactive");  // upgrade from v1.8, default work hours
  wake(start);
  assert(inactive.from == 1380 && inactive.until == 420);
  flash["cfg"][2] = 9;
  flash["cfg"][3] = 21;
  wake(start + 5);
  assert(inactive.from == 1260 && inactive.until == 540);
  flash["cfg"][2] = 0;
  flash["inactive"] = {255, 255, 0, 0};
  wake(start + 10);
  assert(inactive.from == 1380 && inactive.until == 420);
  // Settings > Sync > Inactive hours. Cross midnight, subtract fifteen
  // minutes and move the wake-up time by one minute. Persist across reboot.
  Buttons b;
  b.settings(); b.select(); b.down(); b.select();
  b.select(); b.select(); b.down(3); b.select(); b.back();
  b.down(); b.select(); b.down(4); b.select();
  for (int i = 0; i < 5; ++i) b.back();
  wake(start + 20, pwr, b.presses);
  assert(inactive.from == 1425 && inactive.until == 421 && board.connections == 1);
  capture("sync-hours", board.frames.at(5));
  capture("inactive-hours", board.frames.at(6));
  capture("edit-sleep", board.frames.at(7));
  wake(start + 80, -1);
  assert(inactive.from == 1425 && inactive.until == 421 && st.nextSyncAt == UINT32_MAX);
  cfg.syncMin = 30;
  saveSettings();
  wake(at(23, 30), boot, {{boot, 0}});
  assert(st.nextSyncAt == at(31, 1));
  expectAlarm(at(23, 45));
  const int count = board.connections;
  st.nextSyncAt = at(23, 45);  // a pending sync from the old schedule
  wake(at(23, 45));
  assert(board.connections == count && st.nextSyncAt == at(31, 1));
  const auto asleep = board.panel;
  wake(at(23, 46), boot, {{boot, 0}});
  assert(board.connections == count + 1 && st.nextSyncAt == at(31, 1));
  assert(asleep == board.panel && atWifiStart != asleep && board.holds.empty());
  assert(board.fullRefreshes == 0 && !sameAboveTimeline(asleep, atWifiStart));
  wake(at(31, 1));
  assert(board.connections == count + 2 && st.nextSyncAt == at(31, 31));
  inactive = {12 * 60, 13 * 60};
  saveSettings();
  wake(at(35, 50), boot, {{boot, 0}});
  assert(st.nextSyncAt == at(37));
  inactive = {720, 720};
  saveSettings();
  wake(at(36, 10), boot, {{boot, 0}});
  assert(st.nextSyncAt == at(36, 40));
  inactive = {};
  saveSettings();
  wake(at(4 * 24 + 22, 50), boot, {{boot, 0}});  // Friday into the weekend
  assert(st.nextSyncAt == at(7 * 24 + 7));
  cfg.weekends = true;
  saveSettings();
  wake(at(4 * 24 + 22, 55), boot, {{boot, 0}});
  assert(st.nextSyncAt == at(5 * 24 + 7));
  // A retry due just after bedtime should not turn on the radio.
  board.online = false;
  wake(at(5 * 24 + 22, 59), boot, {{boot, 0}});
  assert(st.fails == 1 && st.nextSyncAt == at(6 * 24 + 7));
  puts("PASS  old hours, clock editor, overnight, daytime, disabled, weekends, manual and automatic sync");
}

static void sleepyBoot() {
  init("[" + meeting(at(24, 50) - start) + "]");
  withWeather();
  for (auto motion : {Motion::On, Motion::Off}) {
    cfg.motion = motion;
    saveSettings();
    for (int hour : {23, 24}) {
      const auto now = at(hour, 15);
      wake(now);
      const Frame sleeping = board.panel;
      assert(hasPin() == (hour == 24));
      board.online = hour == 23;
      board.networkDelay = 1750;
      wake(now + 5, boot, {{boot, 0}});
      assert(board.panel == sleeping && !board.fullRefreshes && board.holds.empty());
      assert(board.frames.size() == 2 + CLEAN_FRAMES && atWifiStart == board.frames[0]);
      assert(atWifiStart != sleeping && !uiSyncing && board.tones.empty());
      int changed = 0;
      for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x) {
          if (lit(sleeping, x, y) == lit(atWifiStart, x, y) || nearKeys(x, y)) continue;
          if (x >= 73 && y >= 14 && y < 149) ++changed;
          else assert(x < 73 && y >= 5 && y < 44);
        }
      assert(changed > 500);
      const std::string name = hour == 23 ? "sleep-boot" : "sleep-boot-agenda";
      capture(name, sleeping);
      capture(name + "-calendar", atWifiStart);
      board.online = true;
    }
  }
  puts("PASS  sleepy BOOT calendar, with and without timeline, animation preference, success and failure");
}
}  // namespace agendaTest
