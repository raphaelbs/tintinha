// Without Wi-Fi, Ploc and the menu lead to the setup, and a phone gets through it.
#pragma once

namespace wifiTest {
using Reply = std::map<std::string, std::string>;

static void lose(uint32_t at = start - 1150) {
  noNetworks = noCalendar = false;
  added = {};
  init("[" + meeting(0) + "]");
  board.online = false;
  wake(at, ploc, {{ploc, 0}});
  assert(st.fails == 1 && wifiDown() && !board.hotspot);
  board.connections = 0;
  joining = "";
}

// A page has no internet, so it brings its own picture and asks for nothing else.
static void savePage(const std::string &name, const String &html) {
  assert(html.find("<html lang=") != String::npos && html.find("src=\"data:image/bmp;base64,Qk") != String::npos);
  assert(html.find("src=http") == String::npos && html.find("<link") == String::npos && html.length() < 20000);
  if (output) std::ofstream(std::string(output) + "/" + name + ".html") << html;
}

static void hint() {
  lose();
  const auto offline = board.panel;
  capture("wifi-hint", offline);
  wake(start - 900, alarm);  // still there after a wake that has nothing to do with Wi-Fi
  assert(wifiDown() && !board.fullRefreshes);
  // During a meeting Ploc asks about the meeting, so there is no hint to follow.
  wake(start + 1);
  const auto busy = board.panel;
  capture("wifi-hint-busy", busy);
  wake(start + 60, ploc, {{ploc, 0}, {ploc, 1200, 750}});
  assert(!board.connections && joining.empty() && !board.hotspotAt);
  // A calendar that answers with an error is not a Wi-Fi problem.
  init("[" + meeting(0) + "]");
  board.calendarCode = 503;
  wake(start - 1150, ploc, {{ploc, 0}});
  assert(st.fails == 1 && !wifiDown());
  wake(start - 1140, ploc, {{ploc, 0}});
  assert(board.connections == 3 && !board.hotspotAt);
  puts("PASS  Wi-Fi hint while free, none during a meeting or after a calendar error");
}

// Everything that can go wrong with a phone, in one visit.
static void phone() {
  lose();
  board.nearby = {"Cafe", "Neighbor <2>", "Cafe", "", "Office of the third floor 5"};
  board.phoneJoins = 4000;
  board.phoneOpens = 0;
  wake(start - 1100, ploc, {{ploc, 0}, {ploc, 40000}});
  // Looking, QR code, joined, hint about mobile data, then back to the status.
  assert(!board.hotspot && !board.connections && !board.fullRefreshes && wifiDown());
  assert(board.frames.size() == 5);
  const char *names[] = {"looking", "join", "open", "help"};
  for (int i = 0; i < 4; ++i) {
    assert(board.frames[i] != board.frames[i + 1]);
    capture(String("wifi-") + names[i], board.frames[i]);
  }
  // The phone gives up on a network without internet: show how to join again.
  board.phoneLeaves = 9000;
  wake(start - 1050, ploc, {{ploc, 0}, {ploc, 20000}});
  assert(board.frames.size() == 5 && board.frames[1] == board.frames[3] && board.frames[2] != board.frames[1]);
  board.phoneLeaves = 0;

  board.phoneOpens = 1500;
  board.online = true;
  board.replies = {{{"s", "Neighbor <2>"}, {"p", "wrong password"}}, {{"s", "Neighbor <2>"}, {"p", "right & proper"}}};
  // Ploc accepts Try again, which is selected.
  wake(start - 1000, ploc, {{ploc, 0}, {ploc, 14000}});
  assert(joining == "Neighbor <2>/wrong password Neighbor <2>/right & proper ");
  assert(board.submitStatus == 200 && board.connections == 1 && !st.fails && !wifiDown());
  const auto &form = board.form;
  assert(form.find("data-p=1><h1>" + String(tr(S_NO_JOIN)) + "</h1><p class=e>" + tr(S_E_PASS)) != String::npos);
  assert(form.find("value=\"Neighbor &lt;2&gt;\" data-k=p") != String::npos);  // saved with a password that failed
  assert(form.find("value=\"Neighbor &lt;2&gt;\" data-k=p checked") != String::npos && form.find("id=o value=\"\" data-k=t>") != String::npos);
  assert(form.find("id=r1") != String::npos && form.find("id=r3") == String::npos);  // no duplicates or blanks
  assert(form.find("wrong password") == String::npos);
  assert(board.answer.find("<b>Neighbor &lt;2&gt;</b>") != String::npos);
  capture("wifi-failed", board.frames.at(4));
  savePage("wifi-form", form);
  puts("PASS  phone joins, sees no page, leaves, mistypes the password, tries again and the calendar syncs");
}

static void rejoin() {
  lose();
  board.nearby = {"Cafe", "Office-test"};
  board.online = true;
  wake(start - 1100, ploc, {{ploc, 0}});
  assert(joining == "Office-test/pw-test " && !board.hotspotAt && board.connections == 1);
  assert(!st.fails && !wifiDown() && st.lastSyncOk >= start - 1100);
  // The access point of a hidden network, known by its address.
  lose();
  board.nearby = {"Cafe", ""};
  board.online = true;
  memset(st.bssid, 0x11, sizeof st.bssid);
  st.netIdx = 1;
  wake(start - 1100, ploc, {{ploc, 0}});
  assert(joining == "Office-test/pw-test " && !board.hotspotAt && !wifiDown());
  puts("PASS  Ploc returns to a saved or hidden network that is back in range");
}

static void menu() {
  lose();
  Buttons plain;
  plain.back();
  wake(start - 1100, plic, plain.presses);
  capture("wifi-menu", board.frames.at(0));
  const auto carousel = board.frames.at(0);
  board.phoneJoins = 2000;
  board.replies = {{{"s", ""}, {"t", "Typed"}, {"p", ""}}};
  board.nearby = {"Cafe"};
  board.online = true;
  Buttons b;
  b.select();  // Wi-Fi
  b.select();  // + Add network
  wake(start - 1050, plic, b.presses);
  assert(board.frames.at(0) == carousel && joining == "Typed/ ");
  assert(board.connections == 1 && !wifiDown() && st.lastSyncOk >= start - 1050);  // no need to leave the menu by hand
  // Online, the menu starts on Meetings and a new network does not close it.
  joining = "";
  board.connections = 0;
  board.replies = {{{"s", "Cafe"}}};
  board.nearby = {"Cafe", "Neighbor <2>", "Office-test"};
  b = {};
  b.down(); b.select(); b.down(3); b.select(); b.t += 14000; b.back(); b.back();
  wake(start - 1000, plic, b.presses);
  assert(board.frames.at(0) != carousel && joining == "Cafe/ " && !board.connections);
  // The page knows which ones need a password, and keeps the calendar link folded.
  const auto &form = board.form;
  assert(form.find("value=\"Cafe\" data-k=o>") != String::npos && form.find("value=\"Neighbor &lt;2&gt;\" data-k=p>") != String::npos);
  assert(form.find("value=\"Office-test\" data-k=s>") != String::npos && form.find("data-p=-1>") != String::npos);
  assert(form.find("<details id=c>") != String::npos && form.find("id=d") == String::npos);
  savePage("wifi-pick", form);
  puts("PASS  offline menu starts on Wi-Fi, then syncs. Online it starts on Meetings and stays open");
}

static void firstSetup() {
  init("[" + meeting(0) + "]");
  noNetworks = noCalendar = true;
  board.online = false;
  joining = "";
  added = {};
  wake(start - 1150, -1);
  assert(!st.lastSyncOk && wifiDown());
  const auto empty = board.panel;
  capture("wifi-none", empty);
  board.online = true;
  board.phoneJoins = 1000;
  board.nearby = {"Home", "Cafe"};
  board.replies = {{{"s", "Home"}, {"p", ""}}};  // a password is missing
  wake(start - 1100, ploc, {{ploc, 0}, {ploc, 20000}});
  assert(board.submitStatus == 400 && joining.empty() && board.panel == empty);
  assert(board.answer.find("href=/>") != String::npos);  // the way back to the form
  savePage("wifi-check", board.answer);
  assert(board.form.find("<div id=d ") != String::npos && board.form.find("<details") == String::npos);  // a step of its own
  savePage("wifi-first", board.form);
  board.replies = {{{"s", "Home"}, {"p", "password"}, {"c", "https://script.google.com/x?t=1"}}};
  wake(start - 1050, ploc, {{ploc, 0}});
  assert(joining == "Home/password " && !wifiDown() && st.lastSyncOk && st.n == 1);
  // Only the calendar link: the saved password still counts.
  noCalendar = true;
  board.connections = 0;
  board.replies = {{{"s", "Home"}, {"p", ""}, {"c", "https://script.google.com/x?t=1"}}};
  joining = "";
  wake(start - 1000, ploc, {{ploc, 0}});
  assert(joining == "Home/password " && board.connections == 1 && !wifiDown());
  puts("PASS  first network and calendar link, missing password, new link with the saved password");
}

static void languages() {
  const auto language = sampleLanguage;
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    sampleLanguage = Lang(lang);
    lose();
    const auto suffix = "-" + std::to_string(lang);
    capture("wifi-hint" + suffix, board.panel);
    board.phoneJoins = 4000;
    board.phoneOpens = 0;
    wake(start - 1100, ploc, {{ploc, 0}, {ploc, 40000}});
    capture("wifi-join" + suffix, board.frames.at(1));
    capture("wifi-open" + suffix, board.frames.at(2));
    capture("wifi-help" + suffix, board.frames.at(3));
    board.phoneOpens = 1000;
    board.replies = {{{"s", "Neighbor"}, {"p", "wrong password"}}};
    wake(start - 1000, ploc, {{ploc, 0}, {plic, 14000}, {ploc, 15000}});
    savePage("wifi-page" + suffix, board.form);
    savePage("wifi-sent" + suffix, board.answer);
    capture("wifi-failed" + suffix, board.frames.at(4));
    Buttons b;
    b.back();
    wake(start - 950, plic, b.presses);
    capture("wifi-menu" + suffix, board.frames.at(0));
    b = {};
    b.select(); b.back(); b.down(); b.select(); b.down(); b.back(); b.back();
    wake(start - 940, plic, b.presses);
    capture("labels-list" + suffix, board.frames.at(1));
    capture("labels-settings" + suffix, board.frames.at(4));
    b = {};
    b.down(); b.select(); b.down(4); b.select(); b.down(6); b.select(); b.down(); b.back(); b.back(); b.back();
    wake(start - 930, plic, b.presses);
    capture("test-row" + suffix, board.frames.at(13));
    capture("test-film" + suffix, board.frames.at(14));
    noNetworks = true;
    added = {};
    board.online = false;
    wake(start - 900, -1);
    capture("wifi-none" + suffix, board.panel);
    lose();
    board.nearby = {"Neighbor"};
    board.phoneJoins = 4000;
    board.phoneOpens = 1000;
    board.online = true;
    board.replies = {{{"s", "Neighbor"}, {"p", "wrong password"}}, {{"s", "Neighbor"}, {"p", "password"}}};
    wake(start - 1000, ploc, {{ploc, 0}, {ploc, 14000}});
    assert(joining == "Neighbor/wrong password Neighbor/password ");
    savePage("wifi-wrong" + suffix, board.form);
  }
  sampleLanguage = language;
  noNetworks = noCalendar = false;
  added = {};
  board = {};
  puts("PASS  Wi-Fi setup in all six languages");
}
}  // namespace wifiTest
