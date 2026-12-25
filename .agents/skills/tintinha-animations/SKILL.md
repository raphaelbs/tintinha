---
name: tintinha-animations
description: Design and test Tintinha's 200 × 200 e-paper animations and screen transitions. Use for Gota 3D, the timeline, sleepy Ploc sync, the WebAssembly simulator, frame inspection, confirmation dialogs, missed taps, flashes, ghosting or residual ink (rastro).
---

# Tintinha e-paper animations

Work from the firmware's drawing functions. A simulator frame represents a requested image. The display keeps its physical image across deep sleep, so a clean final frame alone cannot establish that an effect leaves no trace.

## Pick the update path

| Interaction | Where to start | Invariant |
| --- | --- | --- |
| Menu or Settings click | `pollMenuPress` and `waitKey` in `src/menu.cpp`, `drawCarousel` and `animateTransition` in `src/ui.cpp` | A short Plic (BOOT on the board) advances, a hold reverses. Ploc (PWR) selects, a hold goes back. Preserve the input order, wraparound and the motion preference. |
| Vertical drop | `verticalCarousel`, `dropTile`, `dropCaption` and `src/menu_icons.h` | The selected drop rests on the ground, and only the items that come next are visible, above it. The incoming icon falls and splashes on landing while the last one sinks. Reverse travel skips the impact. Nothing is drawn below `DROP_END`. Keep the battery fixed at top right. Only the selected Info item shows the firmware version. The position dots climb the right edge, first item at the bottom, right over the Plic label. The main carousel has no title. |
| Selecting in the carousel | `plocMenu` in `src/ui.cpp`, `plocBurst` in the tests | The hollow drop fills, bursts and floods the panel, only with animations on. Its last pose is the black that the next screen needs anyway, so never add another one. A pixel only turns black during it, and a waiting click skips to the end. |
| Button labels | `src/keys.h`, `waitKey` in `src/menu.cpp`, `buttonDrops` in the tests | They overlay the screen and never change a layout. They arrive with the click's own update and leave after `KEYS_MS`, in place and without sliding. Restore the saved pixels underneath. Keep a label solid while it moves, with its text on the last pose, so few pixels change color twice. `hideMenuKeys` inks each label where it is and only then shows what was under it. `render` and `renderSwap` do the same after a tapped sync. Never clear a label and ink its place afterward: two black boxes flash where it had just left. A sleeping screen never has them. |
| Opening the menu | `openMenu` in `src/main.cpp`, `openMenuDisplay` in `src/ui.cpp`, `menuOpening` in the tests | Start from the picture on the panel, including the sync mark if Plic was pressed during a sync. One partial at `epaper154::WHOLE`, no flash. Use a full repaint if the picture is unknown. The ink on exit clears what the partials leave. |
| Leaving the menu | `closeMenuDisplay` and `render` in `src/ui.cpp`, `checkMenuExit` in the tests | Ink the whole panel once, then draw the status over it without powering off in between. Keep the ink even when a full refresh is due. |
| Another menu screen, or a carousel at rest | `presentScreen` in `src/ui.cpp`, `cleanCarousel` in `src/keys.h`, `menuTraces` in the tests | Black once, then the new screen. A step in the same screen never blinks and a waiting click skips the cleaning. |
| Manual sync while free | `showStatus` in `src/main.cpp`, `renderSyncStart` and `syncPose` in `src/ui.cpp`, `speechBubble` in `src/status.h`, `quintal::picture` in `src/quintal.h`, `syncTest::scenes` | A short Ploc gives feedback before Wi-Fi. Sync temporarily owns the speech bubble and the artwork. `picture` chooses the resting scene, and its `sync` pointer is the same scene with a calendar (`sync_X.pbm` for `X.pbm`). Never choose the calendar drawing separately. The calendar drawing must be the target from the first pose, so each of its pixels is driven one way only and just the icon and the button labels move. Restore the picture and any active reminder afterwards. Keep the icon clear of translated text and preserve a Plic tap during sync. |
| Sync during inactive hours | `sleepySync`, `sync_sleep_*.pbm`, `agendaTest::sleepyBoot`, `syncTest::reminderDuringRest` | Keep the calendar in the illustration and the **...?** bubble separate. The bubble belongs to the Sleep mood. A reminder wakes her up, so she speaks as usual. Test both animation settings and both Wi-Fi outcomes. A stable scene uses three partial refreshes, one of them to ink the labels, with no short pulse burst. Preserve the moon in cloudy night art. |
| Timeline movement | `shownView` in `src/main.cpp`, `drawTimeline` in `src/status.h` and `blocks` in `src/timeline.h` | Compare against the minute last drawn on the panel. Use the same visible blocks in the drawing and hash. Check the four-hour boundary, local midnight, and a Ploc tap or dialog that crosses a tick. |
| Confirmation or return from a dialog | `askConfirmation` in `src/menu.cpp`, `showPrompt` and `drawPrompt` in `src/ui.cpp` | Reuse the same two choices. Plic changes only the selection rows. Restore from the last displayed choice, including a refusal and timeout. `Confirmation::pictured` swaps the header and question for Tintinha and her bubble. Check both the live menu buffer and a wake from sleep. |
| Firmware update | `offerInstall` in `src/menu.cpp`, `drawUpdating`, `drawGauge` and `drawUpdateFailed` in `src/ui.cpp` | Only the drop gauge and its percentage change between progress steps. Check the text in all six languages with `updateTest::confirmation`. |
| Ordinary status or selection change | `viewHash`, `renderSwap` and `present` | Reconstruct the previous image only when its hash matches. Include new pixel-affecting state in the hash. `uiKnown` keeps the frame buffer valid from the first drawing of a wake until deep sleep, so `render` needs no hash after that. Use one full repaint if the previous image is unknown. That happens on purpose after a new battery reading, a cable change or a scheduled sync that changed the calendar before anything was drawn, to clean the panel. See `knownPictures`. |

For what the buttons do and say, start with [AGENTS.md](../../../AGENTS.md). Design the final pose first. Keep the selected 48 px drop hollow with a thick rim, and use outlined 28 px and 22 px drops for the four items above it. Project the outline one scanline at a time. `drawSmallIcon` in `src/menu_icons.h` draws the 11 × 11 glyphs at native resolution. Check that each has a gap to its outline. Preserve the saved offsets and the existing values of `Motion`.

**Settings → Screen & sound → Animations** toggles fast transitions in the carousel and manual Ploc sync. The same vertical layout stays in place with motion off. Test upgrades with `motionUpgrade`.

Use one bounded burst per intentional interaction. Poll both keys during the whole display wait, including full repaints and settling. Keep sampling when events are already queued. Use the press and release times to distinguish a tap from a hold. A pending key can skip the remaining poses, but each step must settle and reach HOLD before the next action. Keep Ploc sync feedback outside the menu queue. Scheduled syncs, idle time and countdown ticks should stay quiet.

## Review the whole transition

Test the source, motion, settling, idle image and exit. A clean destination and balanced pulses can hide a flash of overlapping labels. For a new transition, flicker, a persistent outline or a change to the masks, read [Pulse balance and residual ink](references/ghosting.md).

1. Match the user's button sequence. Include a single tap, the last tap of a burst, a reversal during a refresh and a return to sleep when relevant. Compare with motion off. Check stationary regions against the source and the destination against a clean render.
2. Run the host tests. The panel mock checks the two mask planes against the independent drawing at each refresh. `auditScan` checks every short scan through HOLD, including those after the last pose. For carousel steps use `checkLanding` with an independently expected destination too.
3. Open `motion.html` in the captures directory. Step past landing to HOLD. Inspect the drawing, controller target and gray pulse model together. If the report flags a scan, fix the mismatch before relying on the final PBM. With a field regression, check that the failing firmware actually trips the new test.
4. State which checks ran on the host and which ran on a badge. A simulated pass cannot establish physical ghosting, contrast or timing.

## Check the firmware

From the repository root on Linux, build once to get the display libraries and generated version header. The path overrides avoid the Windows defaults in `platformio.ini`.

```bash
set -euo pipefail
export PLATFORMIO_BUILD_DIR="${PLATFORMIO_BUILD_DIR:-$PWD/.pio/build}"
export PLATFORMIO_LIBDEPS_DIR="${PLATFORMIO_LIBDEPS_DIR:-$PWD/.pio/libdeps}"
pio run -e epaper154
screens=$(mktemp -d)
bash test/simulate.sh "$screens"
printf 'Replay saved in %s/motion.html\n' "$screens"
```

Append `en` to the simulation command for English captures. Inspect the 200 × 200 PBMs at integer zoom. For example, `drop3d-main-3-next-0.pbm` through `-next-4.pbm` lead to `drop3d-main-3.pbm`. The index identifies the **destination**. Inspect reverse frames as well. The corresponding Ploc sequences start with `boot-` and `boot-countdown-`.

Extend the affected scenario in `test/sim/scenarios.cpp`. Use `checkFiveDrops` for the outlines, `checkTurn` for direction and stationary regions, `motionSettings` for slow displays and `rapidMenuTaps` for five taps to Battery or six to Exit. For sleep and dialog transitions see `bootFeedback`, `powerDuringSync`, `endMenu` and `test/sim/update_cases.h`. Give `wake` a fourth argument naming the sequence to include its animated steps in the replay.

For timeline changes, run `test/sim/agenda_cases.h` through the same simulator. Check a 15-minute meeting, a clipped block and a sync that drops past events from the relay response. Keep the final Ploc pose identical to a clean render in all six languages. [Rebuild README images](../../../SETUP.md#testing-before-a-push) from the captured frames. The GIFs compress elapsed time and omit the settling pulses.

## Browser inspection

Use [the simulator guide](references/simulator.md) to reproduce an interaction in the browser, compare the exact drawing with the estimated ink and verify the result against the native harness. The public build follows the released firmware. Use a local build to investigate unpublished changes.
