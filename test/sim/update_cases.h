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
  wake(start - 1180, boot, {{boot,0}, {pwr,750}, {boot,1200}});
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
  wake(start - 1140, boot, {{boot,0}, {pwr,8200}});
  assert(board.updates == 2 && board.ms >= 10000 && board.ms < 11000);
  assert(board.frames.at(2) == no && sameAboveTimeline(board.panel, sleeping) && ota.download.empty());
  wake(start - 1120, boot, {{boot,0}, {boot,900,700}});
  assert(board.frames.at(1) == yes && sameAboveTimeline(board.panel, sleeping) && ota.download.empty());
  assert(board.updates == 3 && board.ms < 3000);
  expectAlarm(start - 900);

  // The manual check works even when automatic installations are disabled.
  prepare(false);
  try {
    wake(start - 1100, boot, {{boot,0}, {pwr,700}, {pwr,1050}, {boot,1450}});
    assert(false && "manual installation did not restart");
  } catch (const sim::Restart &) {}
  assert(ota.download == base + "download/v9.8.7/firmware.bin" && ota.downloadOnline);
  assert(board.connections == 2 && board.updates == 1 && board.flash.count("pending"));
  assert(board.frames.at(1) == yes && board.frames.at(2) == no && board.frames.at(3) == yes);
  assert(!board.fallingEdge && !board.flash.count("ended"));
  puts("PASS  manual sync reuses Wi-Fi, asks even with auto off, cancels, times out and installs only on BOOT");
}

static void interruptions() {
  prepare(false);
  const auto sleeping = board.panel;
  for (auto reply : {sim::Response{302, base + "tag/v" + fwVersion()},
                     sim::Response{302, base + "tag/v0.0.1"}, sim::Response{503, ""}}) {
    ota.replies[base + "latest"] = reply;
    wake(start - 1170 + board.updates * 5, boot, {{boot,0}});
    assert(board.frames.size() == 2 + CLEAN_FRAMES && board.panel == sleeping && !st.fails && !st.lastErr[0]);
  }
  assert(board.updates == 3 && board.connections == 4 && ota.download.empty());
  board.online = false;
  wake(start - 1140, boot, {{boot,0}});
  assert(st.fails == 1 && board.updates == 3 && board.connections == 5);

  prepare();
  ota.delayMs = 1200;
  wake(start - 1120, boot, {{boot,0}, {pwr,700}, {boot,1900,700}});
  assert(board.holds.size() == 1 && board.fullRefreshes == 1 && sameAboveTimeline(board.panel, sleeping));
  assert(board.updates == 1 && board.ms < 5000 && ota.download.empty());
  // A BOOT tap during lookup or still held when the dialog opens is not consent.
  wake(start - 1100, boot, {{boot,0}, {boot,1120,500}});
  assert(board.ms > 11000 && sameAboveTimeline(board.panel, sleeping) && ota.download.empty());
  ota.delayMs = 0;
  ota.complete = false;
  wake(start - 1060, boot, {{boot,0}, {boot,900}, {pwr,2200}});
  assert(!ota.download.empty() && !board.flash.count("pending"));
  assert(!st.fails && sameAboveTimeline(board.panel, sleeping) && !board.flash.count("ended"));
  expectAlarm(start - 900);

  prepare();
  ota.delayMs = 3000;
  wake(start - 602, boot, {{boot,0}});  // an alert comes due while looking up the release
  assert(board.updates == 1 && ota.download.empty() && board.frames.size() == 2 + CLEAN_FRAMES);
  assert(board.tones == std::vector<int>{reminderFrames});
  wake(start + 1);
  wake(start + 10, boot, {{boot,0}, {boot,900}});
  assert(board.updates == 1 && board.flash.count("ended"));
  puts("PASS  no extra prompt on offline, old or failed lookup, PWR, alert or active meeting, no stale BOOT");
}

static void confirmation() {
  prepare();
  for (int lang = 0; lang < LANG_COUNT; ++lang) {
    cfg.lang = lang;
    saveSettings();
    wake(start - 1190 + 30 * lang);
    const auto before = board.panel;
    wake(start - 1180 + 30 * lang, boot, {{boot,0}, {pwr,900}, {boot,1400}});
    assert(board.panel == before && ota.download.empty());
    capture("install-" + std::to_string(lang), board.frames.at(1));
    capture("dismiss-" + std::to_string(lang), board.frames.at(2));
  }
  prepare();
  board.network = 0;
  Buttons b;
  b.down(); b.select(); b.select(); b.select(); b.back(); b.back();
  wake(start - 1160, pwr, b.presses);
  assert(board.forgotten == -1);
  capture("forget-cancel", board.frames.at(3));
  b = {};
  b.down(); b.select(); b.select(); b.down(); b.select(); b.back(); b.back();
  wake(start - 1120, pwr, b.presses);
  assert(board.forgotten == 0 && !board.flash.count("ended"));
  puts("PASS  confirmation in six languages and shared Wi-Fi removal prompt defaults to Cancel");
}

static void menuAndStatus() {
  prepare();
  const auto sleeping = board.panel;
  wake(start - 1180, boot, {{boot,0}, {pwr,850}, {boot,1300}});
  const auto install = board.frames.at(1), cancel = board.frames.at(2);
  Buttons b;
  b.down(3); b.select(); b.down(); b.select();  // Updates > Check now
  b.down(); b.select(); b.back(); b.back();
  wake(start - 1150, pwr, b.presses);
  assert(board.frames.at(7) == install && board.frames.at(8) == cancel);
  assert(board.panel == sleeping && board.updates == 2 && ota.download.empty());
  capture("updates", board.frames.at(3));
  capture("update-options", board.frames.at(4));
  checkDropExit();
  b = {};
  b.down(3); b.select(); b.select(); b.back(); b.back();
  wake(start - 1120, pwr, b.presses);
  assert(!cfg.autoUpdate && !board.flash.at("cfg").at(11));
  cfg.motion = Motion::Off;
  saveSettings();
  // With the static sync indicator, BOOT can arrive during the PWR repaint.
  board.scanMs = 100;
  wake(start - 1100, boot, {{boot,0}, {pwr,1600}, {boot,1730}});
  assert(board.frames.at(2) == install && board.frames.at(3) == cancel);
  assert(sameAboveTimeline(board.panel, sleeping) && board.ms < 4000 && ota.download.empty());
  // A calendar change invalidates the cached status under the confirmation.
  board.scanMs = 0;
  board.events = "[" + meeting(3600) + "]";
  wake(start - 1080, boot, {{boot,0}, {boot,1400,700}});
  assert(board.fullRefreshes == 1 && board.panel != sleeping && st.ev[0].s == start + 3600);
  const auto changed = board.panel;
  wake(start - 1060);
  assert(board.frames.empty() && board.panel == changed);
  expectAlarm(start - 900);

  prepare();
  board.adc = 1770;
  wake(start - 1120, boot, {{boot,0}});
  assert(board.updates == 1 && uiBattPct < 30 && board.ms < 5000 && ota.download.empty());
  board.usb = true;
  wake(start - 1100, boot, {{boot,0}});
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
  wake(start - 1080, boot, {{boot,0}});
  assert(board.updates == 3 && board.ms < 3000 && ota.download.empty());
  assert(board.frames.size() == 2 + CLEAN_FRAMES && !board.flash.count("pending"));
  puts("PASS  eligible scheduled updates still install and the next BOOT skips a rolled-back version");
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
