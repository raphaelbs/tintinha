---
name: tintinha-animations
description: Design, simulate or debug motion on Tintinha's 200 × 200 e-paper badge. Use for the 3D drop (Gota 3D), carousel perspective, BOOT sync feedback, missed taps during refresh, flicker, ghosting or residual ink (rastro).
---

# Tintinha e-paper animations

Work from the firmware's drawing functions. A simulator frame represents a requested image. The display keeps its physical image across deep sleep, so a clean final frame alone cannot establish that an effect leaves no trace.

## Pick the update path

| Interaction | Where to start | Invariant |
| --- | --- | --- |
| Menu or Settings click | `src/menu.cpp`, `drawCarousel` and `animateTransition` in `src/ui.cpp` | A short PWR advances, a hold reverses. BOOT selects, a hold goes back. Preserve wraparound and the saved effect. |
| Vertical drop | `verticalCarousel`, `dropTile`, `dropCaption` and `src/menu_icons.h` | The incoming icon descends and splashes on landing. Reverse travel skips the impact. The top bar and version stay fixed. |
| Manual sync from sleep | `showStatus` in `src/main.cpp`, `renderSyncStart` and `syncPose` | A short BOOT while free gives feedback before Wi-Fi. Keep the reminder time visible and preserve a PWR tap during sync. |
| Ordinary status or selection change | `viewHash`, `renderSwap` and `present` | Reconstruct the previous image only when its hash matches. Include new pixel-affecting state in the hash. Use a full repaint if the previous image is unknown. |

Design the selected, readable final pose first. Reuse the one-bit tile and inverse projection for tilt. Keep labels legible at rest. For new persisted effects, append the enum value before `Count`, keep translations in matching order and preserve old settings.

Use one bounded burst per intentional interaction. Keep `None` available without rapid scans. During a carousel burst, the busy callback polls and latches the next key so the current motion can finish early. Keep BOOT feedback outside that menu queue. Scheduled syncs, idle time and countdown ticks should stay quiet.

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

Extend the affected scenario in `test/sim/scenarios.cpp`. Use `checkTurn` for direction, wrap and static regions, `motionSettings` for queued input and a slow panel, and `bootFeedback` and `powerDuringSync` for sleep transitions. Distinguish pixel comparisons, controller commands and actual observations on a badge when reporting results.
