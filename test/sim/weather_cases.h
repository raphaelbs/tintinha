// Included by scenarios.cpp to use the real setup(), simulated radio and keys.
#pragma once

namespace weatherTest {
using namespace weather;

static String forecast(uint32_t first, const std::vector<int> &code = {0, 61, 80, 3, 2, 45, 51, 95, 71, 1, 0}) {
  std::string times, temps, codes, daylight, wind;
  for (int i = 0; i < 24; ++i) {
    if (i) { times += ','; temps += ','; codes += ','; daylight += ','; wind += ','; }
    times += std::to_string(first + i * 3600);
    const int sky = code[min(i, int(code.size()) - 1)];
    temps += sky == 71 ? "-3.6" : "24.6";
    codes += std::to_string(sky);
    daylight += i < 9 ? "1" : "0";
    wind += sky == 1 ? "33.5" : "7.8";
  }
  return R"({"hourly":{"time":[)" + times + R"(],"temperature_2m":[)" + temps +
         R"(],"weather_code":[)" + codes + R"(],"is_day":[)" + daylight +
         R"(],"wind_speed_10m":[)" + wind + "]}}";
}

static Buttons settings() {
  Buttons b;
  b.settings(); b.down(5); b.select();
  return b;
}

static void toggle(uint32_t now) {
  auto b = settings();
  b.select(); b.back(); b.back(); b.back();
  wake(now, plic, b.presses);
}

constexpr uint32_t firstHour = start - 3600;
constexpr char place[] = R"({"success":true,"city":"Recife","region":"Pernambuco","country_code":"BR","latitude":-8.054,"longitude":-34.8813})";

static void prepare() {
  board.network = 0;
  board.ipLocation = place;
  board.forecast = forecast(firstHour);
}

static void schedule() {
  init("[" + meeting(54000) + "]");
  prepare();
  static_assert(offsetof(Settings, weatherEnabled) == 25);
  board.flash["cfg"].resize(25);  // update from v1.5.0
  wake(start - 1190, ploc, {{ploc, 0}});
  assert(!cfg.weatherEnabled && board.weatherRequests.empty());
  board.flash["cfg"].push_back(255);
  wake(start - 1180, ploc, {{ploc, 0}});
  assert(!cfg.weatherEnabled && board.weatherRequests.empty());
  const Frame off = board.panel;
  toggle(start - 1100);
  assert(cfg.weatherEnabled && board.flash["cfg"].at(25) == 1);
  assert(board.weatherRequests.size() == 2);
  assert(board.weatherRequests[0].startsWith("https://ipwho.is/?fields="));
  assert(board.weatherRequests[1].find("latitude=-8.05&longitude=-34.88&hourly=") != String::npos);
  for (const auto &url : board.weatherRequests)
    for (const char *secret : {"Home-test", "pw-test", "example.invalid", "Reunião", "Product", "t=test"})
      assert(url.find(secret) == String::npos);
  assert(!strcmp(city().name, "Recife") && at(start - 1).celsius == 25);
  assert(board.panel != off && at(start - 1).sky == Sky::Clear);
  capture("clima-off", board.frames.at(9));
  capture("clima-on", board.frames.at(11));
  capture("clima-live", board.panel);
  expectAlarm(start);
  const int connections = board.connections;
  const Frame sunny = board.panel;
  wake(start + 1);
  assert(board.frames.size() == 1 && !board.fullRefreshes && board.panel != sunny);
  assert(board.connections == connections && board.weatherRequests.size() == 2 && board.tones.empty());
  expectAlarm(start + 7200);  // consecutive equivalent hours need no alarm
  wake(start + 3601);
  assert(board.frames.empty() && board.connections == connections);
  expectAlarm(start + 7200);
  const Sky expected[] = {Sky::Clear, Sky::Rain, Sky::Rain, Sky::Cloudy, Sky::PartlyCloudy,
                          Sky::Fog, Sky::Drizzle, Sky::Storm, Sky::Snow, Sky::Wind, Sky::Clear};
  for (int i = 0; i < 11; ++i) assert(at(firstHour + i * 3600).sky == expected[i]);
  assert(at(firstHour + 8 * 3600).celsius == -4);
  assert(period(10, at(start)) == Period::Morning && period(12, at(start)) == Period::Afternoon);
  assert(period(17, at(firstHour + 9 * 3600)) == Period::Night);
  assert(period(18, at(start)) == Period::Afternoon);
  assert(period(4, {}) == Period::Night && period(5, {}) == Period::Morning);
  assert(period(12, {}) == Period::Afternoon && period(18, {}) == Period::Night);
  assert(!at(firstHour - 1).known() && at(firstHour + 86400 - 1).known() && !at(firstHour + 86400).known());
  assert(nextChange(firstHour + 86000) == firstHour + 86400);
  wake(start + 3800, ploc, {{ploc, 0}});
  assert(board.weatherRequests.size() == 2);  // manual calendar sync still respects the cache
  board.forecast = forecast(start + 10800);
  wake(start + 10810, ploc, {{ploc, 0}});
  assert(board.weatherRequests.size() == 3 && board.weatherRequests.back().find("forecast?") != String::npos);
  toggle(start + 10900);
  wake(start + 11000, ploc, {{ploc, 0}});
  assert(!cfg.weatherEnabled && !at(start + 11000).known() && !city().name[0]);
  City disabled[MAX_CITIES];
  assert(search("Recife", disabled) == -1 && !refresh(start + 11000, Request::Locate));
  assert(board.weatherRequests.size() == 3 && nextChange(start + 11000) == UINT32_MAX);
  puts("PASS  weather opt-in, migration, IP location, nine conditions, local periods, no Wi-Fi for cached changes, expiry");
}

static void locations() {
  init("[" + meeting(54000) + "]");
  prepare();
  toggle(start - 1100);
  board.cityQuery = "  São Paulo, SP  ";
  board.cityResults = R"({"results":[{"name":"Invalid","latitude":91,"longitude":1},
    {"name":"São Paulo","admin1":"Distrito","country_code":"CV","latitude":16.60249,"longitude":-22.90311},
    {"name":"São Paulo","admin1":"São Paulo","country_code":"BR","latitude":-23.5475,"longitude":-46.63611}]})";
  auto b = settings();
  b.down(2); b.select(); b.t += 1800; b.down(); b.select(); b.back(); b.back(); b.back();
  wake(start - 1000, plic, b.presses);
  assert(!board.hotspot && board.submitStatus == 200 && board.form.find("name=q") != String::npos);
  assert(board.form.find("name=p") == String::npos && board.form.find("name=c") == String::npos);
  if (output) std::ofstream(std::string(output) + "/city-page.html") << board.form;
  assert(board.weatherRequests.size() == 4);
  const String query = "?name=S%C3%A3o%20Paulo%2C%20SP&count=5&format=json&language=";
  assert(board.weatherRequests[2].find(query + (sampleLanguage == LANG_EN ? "en" : "pt")) != String::npos);
  assert(board.weatherRequests[3].find("latitude=-23.55&longitude=-46.64&") != String::npos);
  assert(!strcmp(city().name, "São Paulo") && !strcmp(city().country, "BR"));
  capture("clima-qr", board.frames.at(12));
  capture("clima-results", board.frames.at(15));
  wake(start - 950, -1);
  assert(!strcmp(city().name, "São Paulo") && board.weatherRequests.size() == 4);
  board.network = 1;
  board.ipLocation = R"({"success":true,"city":"Belém","latitude":-1.46,"longitude":-48.5})";
  wake(start - 900, ploc, {{ploc, 0}});
  assert(board.weatherRequests.size() == 6 && !strcmp(city().name, "Belém"));
  board.network = 0;
  wake(start - 850, ploc, {{ploc, 0}});
  assert(!strcmp(city().name, "São Paulo") && board.weatherRequests.size() == 6);
  board.ipLocation = place;
  b = settings();
  b.down(3); b.select(); b.back(); b.back(); b.back();
  wake(start - 800, plic, b.presses);
  assert(!strcmp(city().name, "Recife") && board.weatherRequests.size() == 8);
  forget(netAt(0).ssid);
  assert(!at(start).known() && !city().name[0]);
  st.netIdx = 1;
  assert(!strcmp(city().name, "Belém") && at(start).known());
  puts("PASS  phone query, UTF-8, on-badge city selection, per-Wi-Fi persistence, re-detection and forgetting a network");
}

static void cancelPortal() {
  init("[" + meeting(0) + "]");
  prepare();
  toggle(start - 1100);
  const auto previous = board.weatherRequests;
  board.cityQuery = "  ";  // blank submission must leave the form open
  auto b = settings();
  b.down(2); b.select();
  b.t += 17500;  // leave the QR screen open across the first reminder
  b.back(); b.back(); b.back(); b.back();
  wake(start - 620, plic, b.presses);
  assert(!board.hotspot && board.submitStatus == 400 && board.weatherRequests == previous);
  assert(!strcmp(city().name, "Recife") && board.tones == std::vector<int>{reminderFrames});
  assert(board.toneTimes.front() >= start - 600 && board.toneTimes.front() <= start - 599);
  wake(start - 590);
  assert(board.tones.empty());
  puts("PASS  blank phone entry, reminder on QR screen, cancellation without changing location or repeating sound");
}

static void outages() {
  init("[" + meeting(0) + "]");
  prepare();
  cfg.weatherEnabled = 1;
  saveSettings();
  board.weatherCode = 503;
  wake(start - 1150, ploc, {{ploc, 0}});
  assert(board.weatherRequests.size() == 1 && !at(start - 1150).known());
  assert(st.lastSyncOk && !st.lastErr[0] && !st.fails && st.n == 1);
  expectAlarm(start - 900);
  board.weatherCode = 200;
  assert(refresh(start - 1100) && at(start - 1100).known());
  const auto good = board.flash;
  for (int status : {0, 301, 429, 500}) {
    board.weatherCode = status;
    assert(!refresh(start - 1000, Request::Refresh));
    assert(at(start).sky == Sky::Rain && board.flash == good);
  }
  board.weatherCode = 200;
  auto incomplete = forecast(firstHour);
  incomplete.replace(incomplete.find("24.6"), 4, "null");
  for (const auto &json : {String(""), String("{"), String(8200, 'x'), incomplete,
                            forecast(firstHour - 3600), forecast(firstHour + 3600)}) {
    board.forecast = json;
    assert(!refresh(start - 900, Request::Refresh));
    assert(at(start).sky == Sky::Rain && board.flash == good);
  }
  st.netIdx = 1;
  assert(!at(start - 900).known() && !city().name[0]);
  board.ipLocation = R"({"success":false})";
  assert(!refresh(start - 850));
  board.network = 1;
  board.ipLocation = place;
  const auto requests = board.weatherRequests.size();
  // The new network needs location and forecast, but the reminder is close.
  wake(start - 610, ploc, {{ploc, 0}});
  assert(board.weatherRequests.size() == requests && board.tones.empty());
  expectAlarm(start - 600);
  wake(start - 599, ploc, {{ploc, 0}});
  assert(board.weatherRequests.size() == requests && board.tones == std::vector<int>{reminderFrames});
  wake(start - 59, ploc, {{ploc, 0}});
  assert(board.weatherRequests.size() == requests && board.tones == std::vector<int>{reminderFrames});
  st.nextSyncAt = start;
  wake(start + 1);
  assert(board.weatherRequests.size() == requests && board.tones == std::vector<int>{meetingFrames});
  assert(st.n == 1 && !st.lastErr[0] && !st.fails);
  puts("PASS  API failures and invalid forecasts preserve the right cache, calendar, reminders and meeting chime");
}
}  // namespace weatherTest
