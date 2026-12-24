// Labels beside the two side buttons. Included by ui.cpp.
// They sit on top of the screen and take no room in any layout. A label slides in
// plain and gets its text on landing, so few pixels have to change color twice.
#pragma once

struct KeyTag {
  const char *word = nullptr;  // none: just the button's symbol
  bool sync = false;           // two arrows instead of a word
};

constexpr int PLIC_Y = 146;  // the upper button is right beside this row
constexpr int PLOC_Y = 187;  // the lower one is past the bottom edge, so stay in the corner
constexpr int TAG_H = 22, TAG_RIM = 2;
constexpr int SYNC_ICON = 9;

static KeyTag shownTags[2];

static int tagWidth(const KeyTag &tag, int button) {
  useFont(Font::CompactBold);
  const int text = tag.word ? textWidth(tag.word) + 5 : tag.sync ? SYNC_ICON + 5 : 0;
  return 8 + text + keyArtWidth(button) + 6;
}

static void drawKey(const KeyTag &tag, int button, int pose) {
  static constexpr uint8_t away[MOTION_STEPS + 1] = {100, 78, 54, 32, 14, 4, 0};  // percent still off screen
  static const char arrows[] =
    "..####..#" ".#....#.#" "#......##" "#....####" "#........" "#.......#" "#.......#" ".#.....#." "..#####..";
  const int width = tagWidth(tag, button), top = (button ? PLOC_Y : PLIC_Y) - TAG_H / 2;
  int x = 200 - width + (width + TAG_RIM) * away[pose] / 100;
  // A white rim keeps the label apart from text, a selected row or a black button.
  display.fillRoundRect(x - TAG_RIM, top - TAG_RIM, width + 20, TAG_H + 2 * TAG_RIM, 8, WHT);
  display.fillRoundRect(x, top, width + 20, TAG_H, 6, BLK);
  if (pose < MOTION_STEPS) return;
  x += 8;
  if (tag.word) {
    textColor(WHT);
    at(x, top + (langIsCjk() ? 16 : 15));
    put(tag.word);
  } else if (tag.sync) {
    for (int i = 0; i < SYNC_ICON * SYNC_ICON; ++i)
      if (arrows[i] == '#') display.drawPixel(x + i % SYNC_ICON, top + 6 + i / SYNC_ICON, WHT);
  }
  drawKeyArt(button, 200 - 6 - keyArtWidth(button), top + 5, WHT);
}

static void drawKeys(const KeyTag &plic, const KeyTag &ploc, int pose = MOTION_STEPS) {
  if (!pose) return;
  shownTags[0] = plic;
  shownTags[1] = ploc;
  drawKey(plic, 0, pose);
  drawKey(ploc, 1, pose);
}

// Menu screens keep what is under the labels, so hiding them needs no redraw.
constexpr int UNDER_X = 80 / 8, UNDER_Y = PLIC_Y - TAG_H / 2 - TAG_RIM;
static uint8_t under[200 - UNDER_Y][25 - UNDER_X];

static void layMenuKeys(const KeyTag &plic, const KeyTag &ploc, int pose = MOTION_STEPS) {
  for (int y = UNDER_Y; y < 200; ++y)
    memcpy(under[y - UNDER_Y], display._buffer + y * 25 + UNDER_X, sizeof under[0]);
  drawKeys(plic, ploc, pose);
  menuKeysUp = true;
}

// Everything the labels and their rims touch, including their way to the edge.
static void inkKeyArea() {
  for (int button : {0, 1}) {
    const int width = tagWidth(shownTags[button], button) + TAG_RIM;
    display.fillRect(200 - width, (button ? PLOC_Y : PLIC_Y) - TAG_H / 2 - TAG_RIM, width, TAG_H + 2 * TAG_RIM, BLK);
  }
}

static void changeKeys(const std::function<void()> &edit) {
  memcpy(prevFrame, display._buffer, FRAME_BYTES);
  edit();
  fastScan(prevFrame, FRAMES_STATIC);
}

// The labels can leave a shadow. Ink just their area and draw what belongs there
// again, both at regular strength. The rest of the screen is never driven.
static void cleanKeyArea(const std::function<void()> &redraw) {
  changeKeys(inkKeyArea);
  changeKeys(redraw);
}

// The moving icons and captions leave traces across the whole carousel. Once it
// rests, blink the panel. Inking just the traces would show every old caption
// again for a moment.
static void cleanCarousel() {
  auto *rest = (uint8_t *)malloc(FRAME_BYTES);
  if (!rest) return;
  memcpy(rest, display._buffer, FRAME_BYTES);
  inkPanel();
  changeKeys([&] { memcpy(display._buffer, rest, FRAME_BYTES); });
  carouselMoved = false;
  free(rest);
}

// Called after a short idle pause. The next click brings them back.
void hideMenuKeys() {
  if (!menuKeysUp) return;
  auto draw = [](int pose) {
    for (int y = UNDER_Y; y < 200; ++y)
      memcpy(display._buffer + y * 25 + UNDER_X, under[y - UNDER_Y], sizeof under[0]);
    drawKeys(KeyTag(shownTags[0]), KeyTag(shownTags[1]), MOTION_STEPS - pose);
  };
  menuKeysUp = false;
  if (!uiKnown || !fastBuffers()) return;
  const auto clear = [&] { draw(MOTION_STEPS); };
  display.epd2.setBusyCallback(watchMenuKeys);
  // The click that showed them already counted towards the next full refresh.
  if (cfg.motion == Motion::Off || !playPoses(draw, true, 1)) changeKeys(clear);
  if (!pollMenuPress()) {  // a click comes first
    if (carouselMoved) cleanCarousel();
    else cleanKeyArea(clear);
  }
  display.epd2.setBusyCallback(nullptr);
}
