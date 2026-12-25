// Both buttons change jobs from screen to screen. Tell the site what each one
// does right now, from the same arguments the firmware uses to draw. build.sh
// routes these calls here with the linker's --wrap, so src/ needs no changes.
#include "app.h"
#include <ArduinoJson.h>

namespace sim::web {
void postKeys(const char *json);

static std::string shown;
void forgetKeys() { shown.clear(); }

// The upper button is Plic (BOOT) and the lower one is Ploc (PWR).
static void keys(const char *plic, const char *plicHold, const char *ploc, const char *plocHold) {
  JsonDocument d;
  d["type"] = "keys";
  d["boot"].add(plic);
  d["boot"].add(plicHold);
  d["power"].add(ploc);
  d["power"].add(plocHold);
  std::string json;
  serializeJson(d, json);
  if (json == shown) return;
  shown = json;
  postKeys(json.c_str());
}

static void any(const char *job) { keys(job, "", job, ""); }
static void menu(const char *select, const char *back) { keys("Next", "Previous", select, back); }

// The page translates the English names, whatever language the badge speaks.
static const char *english(Str text) {
  const auto lang = cfg.lang;
  cfg.lang = LANG_EN;
  const char *result = tr(text);
  cfg.lang = lang;
  return result;
}

static void screen(const View &v, bool syncing) {
  switch (v.screen) {
    case Screen::Critical: return any("Check");
    case Screen::Maintenance: return any("Exit");
    case Screen::Confirm:
      return menu(english(v.choice ? v.dialog->refuse : v.dialog->accept), english(v.dialog->refuse));
    case Screen::Free: case Screen::Busy: case Screen::NoData:
      // Plic is remembered during a sync and opens the menu afterward.
      if (syncing) return keys("Menu", "", "Wait", "");
      return keys("Menu", "USB mode", v.screen == Screen::Busy ? "End call" : v.wifiDown ? "Wi-Fi" : "Sync", "");
  }
}
}  // namespace sim::web

using namespace sim::web;
// Itanium names are part of the C++ ABI. A changed signature would leave its
// wrapper unused, and web/test.cjs would see a button with the wrong job.
#define WRAP(symbol, name, params) \
  void real_##name params asm("__real_" symbol); \
  void wrap_##name params asm("__wrap_" symbol); \
  void wrap_##name params

#define WRAP_BOOL(symbol, name, params, args) \
  bool real_##name params asm("__real_" symbol); \
  bool wrap_##name params asm("__wrap_" symbol); \
  bool wrap_##name params

WRAP("_Z6renderRK4View", render, (const View &v)) {
  // USB mode listens once its drawing is up. See drawLines below.
  if (v.screen == Screen::Maintenance) any("Wait");
  else screen(v, uiSyncing);
  real_render(v);
  if (v.screen == Screen::Maintenance) screen(v, false);
}
WRAP("_Z10renderSwapRK4ViewbS1_b", swap, (const View &from, bool fromSyncing, const View &to, bool toSyncing)) {
  const bool usb = to.screen == Screen::Maintenance;
  if (usb) any("Wait");
  else screen(to, toSyncing);
  real_swap(from, fromSyncing, to, toSyncing);
  if (usb) screen(to, false);
}
WRAP("_Z15renderSyncStartPK4ViewRS0_", start, (const View *from, const View &v)) {
  screen(v, true);
  real_start(from, v);
}
WRAP("_Z10showPromptRK4ViewPS0_b", prompt, (const View &v, const View *from, bool syncing)) {
  screen(v, false);
  real_prompt(v, from, syncing);
}
WRAP("_Z8drawListPKcPK3Rowiib", list, (const char *title, const Row *rows, int n, int cursor, bool full)) {
  menu(cursor == n - 1 ? "Back" : "Select", "Back");  // every list ends with Back
  real_list(title, rows, n, cursor, full);
}
WRAP("_Z12drawCarouselPKcPK8MenuItemiibi", carousel,
     (const char *footer, const MenuItem *items, int n, int cursor, bool full, int step)) {
  const char *leave = footer ? "Back" : "Exit";  // only a submenu has a footer
  menu(cursor == n - 1 ? leave : "Open", leave);
  real_carousel(footer, items, n, cursor, full, step);
}
// Menus queue taps while the panel is still drawing. The screens below ignore
// them until the drawing ends, so only then do their labels promise a job.
WRAP("_Z9drawLinesPKcPKS0_ib", lines, (const char *title, const char *const *text, int n, bool full)) {
  any("Wait");
  real_lines(title, text, n, full);
  if (title == tr(S_TEST_SCREEN)) keys("Back", "", "Start", "Back");
  else if (n > 2) any("Back");  // one or two lines report progress
}
WRAP("_Z12drawQrScreenPKcS0_PKS0_ib", qr,
     (const char *title, const char *code, const char *const *text, int n, bool full)) {
  any("Wait");
  real_qr(title, code, text, n, full);
  any("Cancel");
}
WRAP("_Z12drawUpdatingPKci", updating, (const char *version, int pct)) {
  any("Wait");
  real_updating(version, pct);
}
WRAP("_Z16drawUpdateFailedv", failed, ()) {
  any("Wait");
  real_failed();
  any("Back");
}
WRAP("_Z16drawBatteryChartv", chart, ()) {
  any("Wait");
  real_chart();
  any("Back");
}
WRAP_BOOL("_Z9testPanelPFbvE", panel, (bool (*cancelled)()), (cancelled)) {
  any("Cancel");
  const bool done = real_panel(cancelled);
  any("Back");
  return done;
}
WRAP_BOOL("_Z9tourPanelPFbvE", tour, (bool (*cancelled)()), (cancelled)) {
  any("Cancel");
  const bool done = real_tour(cancelled);
  any("Back");
  return done;
}
