// The ink drops beside the two side buttons. Included by ui.cpp.
// They sit on top of the screen and take no room in any layout. A drop slides in
// plain and gets its icon on landing, so few pixels have to change color twice.
#pragma once

enum class KeyIcon : uint8_t { Sync, Menu, Enter, Down };

constexpr int KEY_ICON = 9, KEY_X = 190;
constexpr int BIP_Y = 146;  // the upper button is right beside this row
constexpr int POP_Y = 190;  // the lower one is past the bottom edge, so stay in the corner
constexpr int KEY_TIP = 16, KEY_R = 8;  // rows above and below the middle of the round part

// Half the width of each row, from the tip down.
static constexpr int8_t keyDrop[] = {0, 0, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6, 7, 7, 8, 8, 8, 8, 8, 7, 7, 6, 5, 4, 2};
static_assert(sizeof keyDrop == KEY_TIP + KEY_R + 1);

static void drawKey(KeyIcon icon, int cy, int pose) {
  static const char *const art[] = {
    "..####..#" ".#....#.#" "#......##" "#....####" "#........" "#.......#" "#.......#" ".#.....#." "..#####..",
    "#########" "#########" "........." "........." "#########" "........." "........." "#########" "#########",
    "........#" "........#" "..#.....#" ".##.....#" "#########" ".##......" "..#......" "........." ".........",
    "...###..." "...###..." "...###..." "...###..." "#########" ".#######." "..#####.." "...###..." "....#....",
  };
  static constexpr int8_t away[MOTION_STEPS + 1] = {18, 15, 11, 7, 4, 1, 0};
  const int cx = KEY_X + away[pose], top = cy - KEY_TIP;
  // A white rim keeps the drop apart from text, a selected row or a black button.
  for (int row = 0; row < int(sizeof keyDrop); ++row)
    display.fillRect(cx - keyDrop[row] - 1, top + row - 1, 2 * keyDrop[row] + 3, 3, WHT);
  for (int row = 0; row < int(sizeof keyDrop); ++row)
    display.drawFastHLine(cx - keyDrop[row], top + row, 2 * keyDrop[row] + 1, BLK);
  if (pose < MOTION_STEPS) return;
  const char *bits = art[int(icon)];
  for (int y = 0; y < KEY_ICON; ++y)
    for (int x = 0; x < KEY_ICON; ++x)
      if (bits[y * KEY_ICON + x] == '#')
        display.drawPixel(cx + x - KEY_ICON / 2, cy + y - KEY_ICON / 2, WHT);
}

static void drawKeys(KeyIcon bip, KeyIcon pop, int pose = MOTION_STEPS) {
  if (!pose) return;
  drawKey(bip, BIP_Y, pose);
  drawKey(pop, POP_Y, pose);
}

// Menu screens keep what is under the drops, so hiding them needs no redraw.
constexpr int UNDER_X = 176 / 8, UNDER_Y = BIP_Y - KEY_TIP - 2;
static uint8_t under[200 - UNDER_Y][25 - UNDER_X];

static void layMenuKeys(int pose = MOTION_STEPS) {
  for (int y = UNDER_Y; y < 200; ++y)
    memcpy(under[y - UNDER_Y], display._buffer + y * 25 + UNDER_X, sizeof under[0]);
  drawKeys(KeyIcon::Enter, KeyIcon::Down, pose);
  menuKeysUp = true;
}

// Everything the drops and their rims touch, including their way to the edge.
static void inkKeyArea() {
  for (int cy : {BIP_Y, POP_Y})
    for (int row = 0; row < int(sizeof keyDrop); ++row) {
      const int left = KEY_X - keyDrop[row] - 1;
      display.fillRect(left, cy - KEY_TIP + row - 1, 200 - left, 3, BLK);
    }
}

static void changeKeys(uint8_t frames, const std::function<void()> &edit) {
  memcpy(prevFrame, display._buffer, FRAME_BYTES);
  edit();
  fastScan(prevFrame, frames);
}

// The drops can leave a shadow. Ink just their area and draw what belongs there
// again, both at regular strength. The rest of the screen is never driven.
static void cleanKeyArea(uint8_t frames, const std::function<void()> &redraw) {
  changeKeys(frames, inkKeyArea);
  changeKeys(frames, redraw);
}

// The moving drops and captions leave traces across the whole carousel. Once it
// rests, blink the panel. Inking just the traces would show every old caption
// again for a moment.
static void cleanCarousel() {
  auto *rest = (uint8_t *)malloc(FRAME_BYTES);
  if (!rest) return;
  memcpy(rest, display._buffer, FRAME_BYTES);
  inkPanel(FRAMES_MENU);
  changeKeys(FRAMES_MENU, [&] { memcpy(display._buffer, rest, FRAME_BYTES); });
  carouselMoved = false;
  free(rest);
}

// Called after a short idle pause. The next click brings them back.
void hideMenuKeys() {
  if (!menuKeysUp) return;
  auto draw = [](int pose) {
    for (int y = UNDER_Y; y < 200; ++y)
      memcpy(display._buffer + y * 25 + UNDER_X, under[y - UNDER_Y], sizeof under[0]);
    drawKeys(KeyIcon::Enter, KeyIcon::Down, MOTION_STEPS - pose);
  };
  menuKeysUp = false;
  if (!shownKnown || !fastBuffers()) return;
  const auto clear = [&] { draw(MOTION_STEPS); };
  display.epd2.setBusyCallback(watchMenuKeys);
  // The click that showed them already counted towards the next full refresh.
  if (cfg.motion == Motion::Off || !playPoses(draw, true, 1)) changeKeys(FRAMES_MENU, clear);
  if (!pollMenuPress()) {  // a click comes first
    if (carouselMoved) cleanCarousel();
    else cleanKeyArea(FRAMES_MENU, clear);
  }
  display.epd2.setBusyCallback(nullptr);
}
