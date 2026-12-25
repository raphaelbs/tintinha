// A ball rolls across the screen. The same drawing code runs on the board: call
// draw() from setup(), with the pins of the board and `loose` in RTC memory.
#include <epaper154.h>
#include <fstream>

static uint8_t loose = 0;
static epaper154::Panel panel({11, 10, 9, 8, 6, 12, 13}, loose);

static void ball(int x) {
  panel.gfx.fillScreen(GxEPD_WHITE);
  panel.gfx.drawFastHLine(0, 140, 200, GxEPD_BLACK);
  panel.gfx.fillCircle(x, 119, 20, GxEPD_BLACK);
}

static void draw() {
  panel.on();
  panel.show(true, [] { ball(30); });                       // a full refresh, once
  panel.animate(1, 10, [](int pose) { ball(30 + 14 * pose); });  // rolls, short pulses only
  panel.ink();                                              // black once, so the traces go
  panel.show(false, [] { ball(170); });
  panel.off();
}

int main(int argc, char **argv) {
  sim::shown.scanMs = 57;
  sim::shown.fullRefreshMs = 2065;
  draw();
  if (argc > 1) {
    std::ofstream image(argv[1], std::ios::binary);
    image << "P4\n200 200\n";
    for (uint8_t b : sim::shown.panel) image.put(char(~b));
  }
  assert(sim::shown.fullRefreshes == 1 && sim::shown.inks == 1 && !loose);
  printf("PASS  the panel library on its own, %zu pulses in %u ms\n", sim::shown.scans.size(), millis());
}
