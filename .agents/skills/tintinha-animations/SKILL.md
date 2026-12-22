---
name: tintinha-animations
description: Design, simulate or debug motion on Tintinha's 200 × 200 e-paper badge. Use for the 3D drop (Gota 3D), carousel perspective, BOOT sync feedback, missed taps during refresh, flicker, ghosting or residual ink (rastro).
---

# Tintinha e-paper animations

Work from the firmware's drawing functions. A simulator frame represents a requested image. The display keeps its physical image across deep sleep, so a clean final frame alone cannot establish that an effect leaves no trace.

## Pick the update path

| Interaction | Where to start | Invariant |
| --- | --- | --- |
| Menu or Settings click | `pollMenuPress` and `waitKey` in `src/menu.cpp`, `drawCarousel` and `animateTransition` in `src/ui.cpp` | A short PWR advances, a hold reverses. BOOT selects, a hold goes back. Preserve the input order, wraparound and the motion preference. |
| Vertical drop | `verticalCarousel`, `dropTile`, `dropCaption` and `src/menu_icons.h` | The incoming icon descends and splashes on landing. Reverse travel skips the impact. Keep the battery fixed at top right. Only the selected Info item shows the firmware version. Settings shares a line with its dots. The main carousel has no title. |
| Manual sync from sleep | `showStatus` in `src/main.cpp`, `renderSyncStart` and `syncPose` | A short BOOT while free gives feedback before Wi-Fi. Keep the reminder time visible and preserve a PWR tap during sync. |
| Ordinary status or selection change | `viewHash`, `renderSwap` and `present` | Reconstruct the previous image only when its hash matches. Include new pixel-affecting state in the hash. Use a full repaint if the previous image is unknown. |

Design the final pose first. Keep the selected 48 px drop solid and use outlined 22 px and 28 px drops for the four neighbors. Project the outline one scanline at a time. `drawSmallIcon` in `src/menu_icons.h` draws the 11 × 11 glyphs at native resolution. Check that each has a gap to its outline. Preserve the saved offsets and the existing values of `Motion`.

**Settings → Screen & sound → Animations** toggles fast transitions in the carousel and manual BOOT sync. The same vertical layout stays in place with motion off. Test upgrades with `motionUpgrade`.

Use one bounded burst per intentional interaction. Poll both keys during the whole display wait, including full repaints and settling. Keep sampling when events are already queued. Use the press and release times to distinguish a tap from a hold. A pending key can skip the remaining poses, but each step must settle and reach HOLD before the next action. Keep BOOT sync feedback outside the menu queue. Scheduled syncs, idle time and countdown ticks should stay quiet.

For an outline that survives a full refresh, a change to scan masks or a new moving region, read [Pulse balance and residual ink](references/ghosting.md).

## Check the firmware

From the repository root on Linux, build once to get the display libraries and generated version header. The path overrides avoid the Windows defaults in `platformio.ini`.

```bash
set -euo pipefail
export PLATFORMIO_BUILD_DIR="${PLATFORMIO_BUILD_DIR:-$PWD/.pio/build}"
export PLATFORMIO_LIBDEPS_DIR="${PLATFORMIO_LIBDEPS_DIR:-$PWD/.pio/libdeps}"
pio run -e epaper154
screens=$(mktemp -d)
bash test/simulate.sh "$screens"
printf 'Frames saved in %s\n' "$screens"
```

Append `en` to the simulation command for English captures. Inspect the 200 × 200 PBMs at integer zoom. For example, `drop3d-main-3-next-0.pbm` through `-next-4.pbm` lead to `drop3d-main-3.pbm`. The index identifies the **destination**. Inspect reverse frames as well. The corresponding BOOT sequences start with `boot-` and `boot-countdown-`.

Extend the affected scenario in `test/sim/scenarios.cpp`. Use `checkFiveDrops` for the outlines and five labels, `checkTurn` for direction, wrap and static regions, `motionSettings` for the toggle and slow displays, `rapidMenuTaps` for four PWR taps to Battery or five to Exit, followed by BOOT during a refresh, and `bootFeedback` and `powerDuringSync` for sleep transitions. Distinguish pixel comparisons, controller commands and actual observations on a badge when reporting results.
