// Included by scenarios.cpp. All release metadata and downloads are local fixtures.
#pragma once
namespace updateTest {
using sim::ota;
const String base = "https://github.com/raphaelbs/tintinha/releases/";

static void prepare(bool automatic = true) {
  init("[" + meeting(0) + "]");
  cfg.autoUpdate = automatic;
  cfg.motion = Motion::On;
  saveSettings();
  board.updates = 0;
  ota = {};
  ota.replies[base + "latest"] = {302, base + "tag/v9.8.7"};
}

static void manual() {
  prepare();
  const auto sleeping = board.panel;
  st.lastUpdateCheck = 0;  // daily auto-install is due, but this is a manual wake
  wake(start - 1180, ploc, {{ploc,0}, {plic,750}, {ploc,1200}});
  assert(ota.requests == std::vector<String>{base + "latest"} && ota.timeouts.front() == 4000);
  assert(board.connections == 2 && board.frames.size() == 4 && board.fullRefreshes == 0);
  assert(board.panel == sleeping && ota.download.empty() && !board.flash.count("pending"));
  const auto yes = board.frames[1], no = board.frames[2];
  assert(yes != no && !memcmp(yes.data(), no.data(), 123 * 25));
  assert(!lit(yes, 14, 133) && lit(yes, 14, 168) && lit(no, 14, 133) && !lit(no, 14, 168));
  capture("update-install", yes);
  capture("update-cancel", no);

  // An automatic sync immediately after a cancellation must not override it.
  st.nextSyncAt = start - 1160;
  wake(st.nextSyncAt);
  assert(board.updates == 1 && board.connections == 3 && ota.download.empty());
  wake(start - 1140, ploc, {{ploc,0}, {plic,8200}});
  assert(board.updates == 2 && board.ms >= 10000 && board.ms < 11000);
  assert(board.frames.at(2) == no && sameAboveTimeline(board.panel, sleeping) && ota.download.empty());
  wake(start - 1120, ploc, {{ploc,0}, {ploc,900,700}});
  assert(board.frames.at(1) == yes && sameAboveTimeline(board.panel, sleeping) && ota.download.empty());
  assert(board.updates == 3 && board.ms < 3000);
  expectAlarm(start - 900);

  // The manual check works even when automatic installations are disabled.
  prepare(false);
  try {
    wake(start - 1100, ploc, {{ploc,0}, {plic,700}, {plic,1050}, {ploc,1450}});
    assert(false && "manual installation did not restart");
  } catch (const sim::Restart &) {}
  assert(ota.download == base + "download/v9.8.7/firmware.bin" && ota.downloadOnline);
  assert(board.connections == 2 && board.updates == 1 && board.flash.count("pending"));
  assert(board.frames.at(1) == yes && board.frames.at(2) == no && board.frames.at(3) == yes);
  assert(!board.fallingEdge && !board.flash.count("ended"));
  puts("PASS  manual sync reuses Wi-Fi, asks even with auto off, cancels, times out and installs only on Ploc");
}

static void interruptions() {
  prepare(false);
  const auto sleeping = board.panel;
  for (auto reply : {sim::Response{302, base + "tag/v" + fwVersion()},
                     sim::Response{302, base + "tag/v0.0.1"}, sim::Response{503, ""}}) {
    ota.replies[base + "latest"] = reply;
    wake(start - 1170 + board.updates * 5, ploc, {{ploc,0}});
    assert(board.frames.size() == 2 + CLEAN_FRAMES && board.panel == sleeping && !st.fails && !st.lastErr[0]);
  }
  assert(board.updates == 3 && board.connections == 4 && ota.download.empty());
  board.online = false;
  wake(start - 1140, ploc, {{ploc,0}});
  assert(st.fails == 1 && board.updates == 3 && board.connections == 5);

  prepare();
  ota.delayMs = 1200;
  wake(start - 1120, ploc, {{ploc,0}, {plic,700}, {ploc,1900,700}});
  assert(board.holds.size() == 1 && board.fullRefreshes == 0 && sameAboveTimeline(board.panel, sleeping));
  assert(board.updates == 1 && board.ms < 5000 && ota.download.empty());
  // A Ploc tap during lookup or still held when the dialog opens is not consent.
  wake(start - 1100, ploc, {{ploc,0}, {ploc,1120,500}});
  assert(board.ms > 11000 && sameAboveTimeline(board.panel, sleeping) && ota.download.empty());
  ota.delayMs = 0;
  ota.complete = false;
  wake(start - 1060, ploc, {{ploc,0}, {ploc,900}, {plic,2200}});
  assert(!ota.download.empty() && !board.flash.count("pending"));
  assert(!st.fails && sameAboveTimeline(board.panel, sleeping) && !board.flash.count("ended"));
  expectAlarm(start - 900);

  prepare();
  ota.delayMs = 3000;
  wake(start - 602, ploc, {{ploc,0}});  // an alert comes due while looking up the release
  assert(board.updates == 1 && ota.download.empty() && board.frames.size() == 2 + CLEAN_FRAMES);
  assert(board.tones == std::vector<int>{reminderFrames});
  wake(start + 1);
  wake(start + 10, ploc, {{ploc,0}, {ploc,900}});
  assert(board.updates == 1 && board.flash.count("ended"));
  puts("PASS  no extra prompt on offline, old or failed lookup, Plic, alert or active meeting, no stale Ploc");
}

// The exact glyphs, centered. A cut line would end in ".." and shift.
static bool hasText(const Frame &frame, const char *text, int x, int baseline, const uint8_t *font) {
  GFXcanvas1 page(200, 200);
  U8G2_FOR_ADAFRUIT_GFX u8g;
  u8g.begin(page);
  u8g.setFont(font);
  u8g.setFontMode(1);
  u8g.setForegroundColor(1);
  const int width = u8g.getUTF8Width(text), left = x - width / 2;
  u8g.drawUTF8(left, baseline, text);
  int ink = 0;
  for (int y = baseline - 11; y < baseline + 3; ++y)
    for (int i = max(0, left - 2); i < min(200, left + width + 2); ++i) {
      if (page.getPixel(i, y) == lit(frame, i, y)) return false;
      ink += page.getPixel(i, y);
    }
  return ink > 0;
}

static void checkVersions(const Frame &question, const char *latest, const char *current) {
  const bool cjk = langIsCjk();
  const auto large = cjk ? u8g2_font_wqy14_t_gb2312 : u8g2_font_helvB12_tf;
  const auto medium = cjk ? u8g2_font_wqy14_t_gb2312 : u8g2_font_helvB10_tf;
  const auto small = cjk ? u8g2_font_wqy12_t_gb2312 : u8g2_font_helvR08_tf;
  char line[48];
  snprintf(line, sizeof line, "v%s", latest);
  assert(hasText(question, line, 39, 84, large) || hasText(question, line, 39, 84, medium));
  snprintf(line, sizeof line, tr(S_CURRENT_VERSION), current);
  assert(hasText(question, line, 39, 101, small));
}

static void confirmation() {
  prepare();
  ota.replies[base + "latest"] = {302, base + "tag/v10.20.30"};
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    cfg.lang = lang;
    saveSettings();
    wake(start - 1190 + 30 * lang);
    const auto before = board.panel;
    wake(start - 1180 + 30 * lang, ploc, {{ploc,0}, {plic,900}, {ploc,1400}});
    assert(board.panel == before && ota.download.empty());
    checkVersions(board.frames.at(1), "10.20.30", fwVersion());
    // This badge can itself run a longer version than the one built here.
    for (const char *own : {"1.10.9", "10.20.30"}) {
      char current[48];
      snprintf(current, sizeof current, tr(S_CURRENT_VERSION), own);
      const Confirmation question{S_UPDATE_NEWS, S_UPDATE_NEWS, "v10.20.31", current, S_INSTALL, true, S_NOT_NOW, true};
      View prompt{Screen::Confirm};
      prompt.battPct = 65;
      prompt.dialog = &question;
      render(prompt);
      capture("install-from-" + std::string(own) + "-" + std::to_string(lang), board.panel);
      checkVersions(board.panel, "10.20.31", own);
    }
    capture("install-" + std::to_string(lang), board.frames.at(1));
    capture("dismiss-" + std::to_string(lang), board.frames.at(2));
    // The drop fills up without moving Tintinha or the text below.
    Frame last;
    for (int pct : {0, 25, 50, 100}) {
      drawUpdating("10.20.30", pct);
      if (pct) {
        int filled = 0;
        for (int y = 0; y < 200; ++y)
          for (int x = 0; x < 200; ++x) {
            if (lit(last, x, y) == lit(board.panel, x, y)) continue;
            assert(x < 76 && y >= 62 && y < 142);
            filled += y < 124;
          }
        assert(filled > 100);
      }
      last = board.panel;
      char footer[64];
      snprintf(footer, sizeof footer, "v10.20.30 · %s", tr(S_DONT_UNPLUG));
      assert(hasText(last, footer, 100, 191, langIsCjk() ? u8g2_font_wqy12_t_gb2312 : u8g2_font_helvR08_tf));
      capture("updating-" + std::to_string(lang) + "-" + std::to_string(pct), last);
    }
    drawUpdateFailed();
    capture("update-failed-" + std::to_string(lang), board.panel);
    st.shownHash = 0;
  }
  prepare();
  board.network = 0;
  Buttons b;
  b.down(); b.select(); b.select(); b.select(); b.back(); b.back();
  wake(start - 1160, plic, b.presses);
  assert(board.forgotten == -1);
  capture("forget-cancel", board.frames.at(3));
  b = {};
  b.down(); b.select(); b.select(); b.down(); b.select(); b.back(); b.back();
  wake(start - 1120, plic, b.presses);
  assert(board.forgotten == 0 && !board.flash.count("ended"));
  puts("PASS  confirmation in six languages and shared Wi-Fi removal prompt defaults to Cancel");
}

// The real files in news/ go out with each release. They must agree with each
// other and fit the screen. Then check which part of them a badge shows.
static void whatsNew() {
  static const char *const codes[] = {"en", "pt", "es", "fr", "de", "zh"};
  std::vector<std::pair<unsigned, int>> outline;  // version, changes
  std::map<String, String> files;
  bool wide = false;
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    const String name = String("news-") + codes[lang] + ".txt";
    std::ifstream in(std::string("news/") + name);
    assert(in && "run from the repository root");
    std::vector<std::pair<unsigned, int>> mine;
    std::string line, all;
    GFXcanvas1 page(1, 1);
    U8G2_FOR_ADAFRUIT_GFX font;
    font.begin(page);
    font.setFont(lang == LANG_ZH ? u8g2_font_wqy12_t_gb2312 : u8g2_font_helvR08_tf);
    while (std::getline(in, line)) {
      all += line + "\n";
      unsigned a, b, c;
      char rest;
      if (sscanf(line.c_str(), "%u.%u.%u%c", &a, &b, &c, &rest) == 3) {
        mine.push_back({a * 1000000 + b * 1000 + c, 0});
        assert(mine.size() < 2 || mine.back().first < mine[mine.size() - 2].first);  // newest first
      } else {
        assert(!mine.empty() && !line.empty());
        ++mine.back().second;
        if (font.getUTF8Width(line.c_str()) > 176) {
          fprintf(stderr, "FAIL  too wide for the screen, news-%s.txt: %s\n", codes[lang], line.c_str());
          wide = true;
        }
      }
    }
    for (auto [version, changes] : mine) assert(changes >= 1 && changes <= News::MAX);
    if (lang) assert(mine == outline);
    outline = mine;
    files[name] = all;
  }
  assert(!wide);

  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    prepare();
    cfg.lang = lang;
    saveSettings();
    const String name = String("news-") + codes[lang] + ".txt";
    // The newest entry as if it were the next release, over older ones.
    String text = files[name];
    text.replace(0, text.find('\n'), "9.8.7");
    ota.news[name] = text;
    wake(start - 1190);
    const auto before = board.panel;
    wake(start - 1180, ploc, {{ploc, 0}, {plic, 900}, {ploc, 1400}});
    assert(ota.newsRequests == std::vector<String>{base + "download/v9.8.7/" + name});
    assert(sameAboveTimeline(board.panel, before) && ota.download.empty());
    const auto &question = board.frames.at(1);
    assert(!lit(question, 10, 38) && lit(question, 14, 133) == false && !lit(question, 40, 115));
    capture("news-" + std::to_string(lang), question);
  }

  // Someone two versions behind sees both, and how many did not fit.
  prepare();
  ota.news["news-pt.txt"] = ota.news["news-en.txt"] =
    "9.9.0\nNot out yet\n9.8.7\nOne\nTwo\n9.8.0\nThree\nFour\nFive\n1.0.0\nOld\n";
  News news;
  board.wifiActive = true;
  assert(otaNews("9.8.7", news) && news.total == 5 && news.shown == 4);
  assert(!strcmp(news.lines[0], "One") && !strcmp(news.lines[3], "Four"));
  // A broken download, an empty one or a page of HTML leave the plain question.
  for (const char *junk : {"", "<html>\n<b>404</b>\n", "9.8.7\n"}) {
    ota.news["news-pt.txt"] = ota.news["news-en.txt"] = junk;
    assert(!otaNews("9.8.7", news));
  }
  // A long history loses its end, never a whole line in the middle.
  String history = "9.8.7\nOne\n";
  while (history.size() < 5000) history += "Another small change\n";
  ota.news["news-pt.txt"] = ota.news["news-en.txt"] = history;
  assert(otaNews("9.8.7", news) && news.total > 100);
  board.wifiActive = false;
  wake(start - 1170, ploc, {{ploc, 0}, {ploc, 900, 700}});
  capture("news-more", board.frames.at(1));
  puts("PASS  news files agree, fit in six languages, cover skipped versions and survive bad downloads");
}

static void menuAndStatus() {
  prepare();
  const auto sleeping = board.panel;
  wake(start - 1180, ploc, {{ploc,0}, {plic,850}, {ploc,1300}});
  const auto install = board.frames.at(1), cancel = board.frames.at(2);
  Buttons b;
  b.down(3); b.select(); b.down(); b.select();  // Updates > Check now
  b.down(); b.select(); b.back(); b.back();
  wake(start - 1150, plic, b.presses);
  assert(board.frames.at(7) == install && board.frames.at(8) == cancel);
  assert(board.panel == sleeping && board.updates == 2 && ota.download.empty());
  capture("updates", board.frames.at(3));
  capture("update-options", board.frames.at(4));
  checkMenuExit();
  b = {};
  b.down(3); b.select(); b.select(); b.back(); b.back();
  wake(start - 1120, plic, b.presses);
  assert(!cfg.autoUpdate && !board.flash.at("cfg").at(11));
  cfg.motion = Motion::Off;
  saveSettings();
  // With the static sync indicator, Ploc can arrive during the Plic repaint.
  board.scanMs = 100;
  wake(start - 1100, ploc, {{ploc,0}, {plic,1600}, {ploc,1730}});
  assert(board.frames.at(2) == install && board.frames.at(3) == cancel);
  assert(sameAboveTimeline(board.panel, sleeping) && board.ms < 4000 && ota.download.empty());
  // A calendar change invalidates the cached status under the confirmation.
  board.scanMs = 0;
  board.events = "[" + meeting(3600) + "]";
  wake(start - 1080, ploc, {{ploc,0}, {ploc,1400,700}});
  assert(!board.fullRefreshes && board.panel != sleeping && st.ev[0].s == start + 3600);
  const auto changed = board.panel;
  wake(start - 1060);
  assert(board.frames.empty() && board.panel == changed);
  expectAlarm(start - 900);

  prepare();
  board.adc = 1770;
  wake(start - 1120, ploc, {{ploc,0}});
  assert(board.updates == 1 && uiBattPct < 30 && board.ms < 5000 && ota.download.empty());
  board.usb = true;
  wake(start - 1100, ploc, {{ploc,0}});
  assert(board.updates == 2 && board.ms >= 10000 && ota.download.empty());
  puts("PASS  identical menu and sync confirmation, fresh status on dismissal, static controls and low battery");
}

static void automatic() {
  prepare();
  st.lastUpdateCheck = 0;
  st.nextSyncAt = start - 1100;
  try {
    wake(st.nextSyncAt);
    assert(false && "scheduled update did not restart");
  } catch (const sim::Restart &) {}
  assert(board.updates == 1 && ota.downloadOnline && board.flash.count("pending"));
  assert(board.frames.size() == 1 && board.ms < 5000);
  // Simulate restarting the old image. Reset volatile peripherals, keep
  // NVS and let setup() process the pending version on the power-on wake.
  epdOff();
  board.fallingEdge = nullptr;
  board.interruptPin = -1;
  board.wifiActive = false;
  wake(start - 1090, -1);
  assert(otaIsBad("9.8.7") && !board.flash.count("pending"));
  ota.download.clear();
  wake(start - 1080, ploc, {{ploc,0}});
  assert(board.updates == 3 && board.ms < 3000 && ota.download.empty());
  assert(board.frames.size() == 2 + CLEAN_FRAMES && !board.flash.count("pending"));
  puts("PASS  eligible scheduled updates still install and the next Ploc skips a rolled-back version");
}

// The update booted, so its version matches "pending". Until it reaches deep
// sleep a crash still rolls back, and the old image needs that marker to know.
static void probation() {
  prepare(false);
  Preferences().putString("pending", fwVersion());
  ota.probation = true;
  otaBootCheck();  // the new image starts, then crashes
  assert(ota.probation && Preferences().getString("pending", "") == fwVersion());

  wake(start - 1180);  // this time it gets to sleep
  assert(!ota.probation && !board.flash.count("pending") && !otaIsBad(fwVersion()));

  // A power cut between marking the image valid and clearing the marker.
  Preferences().putString("pending", fwVersion());
  otaBootCheck();
  assert(!board.flash.count("pending") && !otaIsBad(fwVersion()));
  puts("PASS  a crash on probation stays on record for the old firmware until the new one sleeps");
}
}  // namespace updateTest
