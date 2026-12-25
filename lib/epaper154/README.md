# epaper154

Fast drawing on the 1.54" e-paper of the Waveshare ESP32-S3-ePaper-1.54 V2 (200 x 200, SSD1681), and a simulated panel to try it on a computer. Tintinha uses both. Nothing in this folder knows about Tintinha.

| Part | What it does |
| --- | --- |
| `src/epaper154.h` | `Panel`: power, full refreshes, updates without a flash and animations, on top of GxEPD2 |
| `src/inktest.h` | `InkTest`: patches to film, to see how a real panel answers |
| `sim/` | A GxEPD2 that runs on a PC, stops on mistakes and records every frame. `ink.js` shades the frames in a browser, and `replay.py` makes a slow-motion page |
| `example/` | A rolling ball, with the least a project has to provide |

## Draw

```cpp
#include <epaper154.h>

RTC_DATA_ATTR uint8_t loose;  // must survive deep sleep, like the picture
epaper154::Panel panel({11, 10, 9, 8, 6, 12, 13}, loose);  // cs, dc, rst, busy, power, sck, mosi

panel.on();
panel.show(false, [] { panel.gfx.fillScreen(GxEPD_WHITE); });   // a full refresh only if one is due
panel.animate(1, 6, [](int pose) { /* draw this pose */ });     // false: nothing happened, use show()
panel.ink();                                                    // black once, before a different screen
panel.off();                                                    // the picture stays
```

The pins in the example are the ones of this board. Set the power pin as an output first, and include `epaper154.h` in one source file only.

## What the panel can and cannot do

| Update | Time | Use it for |
| --- | ---: | --- |
| Full refresh | 2.1 s, flashes | The first picture, and about every 20 changes. `show` counts them |
| `show`, `change` | 0.4 s | A new still picture. Only the pixels that differ are driven |
| `animate` | 57 ms a pose, and up to 4 more at the end | Six to ten poses |

- Black and white only. Gray exists while a pixel is on its way, and `animate` always lands on one of the two.
- Moving shapes leave traces. Call `ink` before the next screen, or once the movement rests.
- After a full refresh, black that no update drives fades once. `Panel` takes care of it, as long as `loose` survives with the picture.
- After deep sleep the frame buffer is gone. Draw the old picture again with `compose` and set `known`, or start with a full refresh.
- The simulated panel fails an update that drives a pixel unevenly, forgets fading black or programs the panel's permanent memory.

The times and the ink come from a video of one panel at room temperature. Another panel, or a cold day, can differ. Film `InkTest` before trusting small differences.

## Simulate

Put a project's own `Arduino.h` first in the include path, then `src` and `sim`, then Adafruit GFX. It provides `millis`, `delay`, the pins and a `sim::PanelLog`. See `example/`, which `test/simulate.sh` builds and runs.

## License

GPL-3.0, like GxEPD2. The fast updates are adapted from [InkBoy](https://github.com/kuslota/esp32-ws154), MIT License, Copyright (c) 2026 kuslota.
