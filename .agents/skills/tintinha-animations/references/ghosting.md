# Pulse balance and residual ink

The current panel is the Waveshare ESP32-S3-ePaper-1.54 V2 with an SSD1681 controller. Read `motionScan`, `fastBegin`, `animateTransition` and `closeMenuDisplay` in `src/ui.cpp` alongside the independent model in `test/sim/GxEPD2_BW.h`.

## Localize the failure

1. Reproduce the same button sequence, including direction, interrupted taps and exit path. Compare the final PBM with a clean render of the same status, language, battery and reminder state.
2. If the pixels differ, inspect `viewHash`, `shownKnown`, the last composed frame and the two masks. A set bit is white in the firmware buffer and black in exported PBM files. The simulation checks buffer equality at hibernation.
3. If the pixels match but a photo shows a rim, inspect how often individual pixels reverse while the shape moves. A clear center and dark edges above and below a drop were the useful clue in the original report. A normal full refresh left a trace, while moving a list selection through the area cleared it.
4. If commands also balance, report what remains uncertain. A simulator cannot measure pigment movement, panel variation or retention. Suggest **Settings → Screen & sound → Menu effect → None** if marks persist. Avoid repeated rapid cycling on a visibly affected display.

## Separate navigation from exit

The v1.6.0 field report confirmed that the drop outline cleared **on exit**. On the same badge, one step from **Reuniões** to **Sincronizar agora** left copies of the moving caption and parts of the icon **inside** the menu. Test these two moments separately. A cleanup at exit cannot change what a stationary user sees after a tap.

For that first step, compare `drop3d-main-0.pbm`, the five `drop3d-main-1-next-*.pbm` poses and `drop3d-main-1.pbm` in order. In Portuguese on v1.6.0, 2,462 pixels in the caption area (`x ≥ 87`, `y = 20..180`) start white, turn black for exactly one pose and finish white. This counts exposure to short reversals. It cannot predict the number of visible marks.

When testing a remedy, keep the same origin, six targets, labels, impact and final frame for a fair comparison. Track both polarities, any extra settling scans, which pixels they touch and whether another key interrupts them. Test isolated taps, rapid taps, long PWR, both carousels and timeout. Check readability on the real panel after **one step**, after a rotation and after exit.

## Count pulses, poses and refreshes separately

- `FRAMES_MOTION = 0` selects a single short scan in this driver. Six target poses can require another seven settling scans and a final all-HOLD scan. A queued press can skip ahead. Keep the final HOLD and stop driving settled pixels.
- A full black-to-white transition takes eight short pulses in the model. With `p` outstanding, the pixel has received `8 - p` pulses. Reversing takes exactly that many back. After the first reverse pulse, `7 - p` remain. On three bit planes, that is a bitwise complement for the changed bits. An unchanged target decrements only its pending count.
- For example, a pixel driven black once has seven pulses pending. If the next pose wants white, send one white pulse and stop. Restarting an eight-pulse countdown on each reversal accumulates an imbalance.
- In `sendMasks` the black and white masks are mutually exclusive. Pixels with neither bit set hold. The host driver models each pixel independently on a scale of 0 to 8. Keep this oracle independent of the packed counter implementation.
- For a closed cycle the sum of signed short pulses must be zero **per pixel**. A screen-wide sum can hide opposing errors. For an open transition compare the drive with the change between its endpoints. Keep normal list and full refreshes separate from short-scan measurements.

## Test the exit and interruptions

Use `dropGhosting` to check two complete rotations in both directions and a tap interrupted by a reverse hold. Inspect `board.scans` for target frames, `board.holds` for burst boundaries and `board.netDrive` for the signed balance. A new effect should cover both ordinary input and early termination.

The vertical carousel remembers whether it was shown during the current menu session. On exit it sweeps just `x = 0..86`, `y = 20..180` black then white with `FRAMES_MENU`, followed by the normal full status repaint. Keep that rectangle aligned with the moving artwork. `checkDropExit` verifies that the sweep leaves every other pixel alone. Exercise **Exit**, held BOOT, timeout and switching the effect inside Settings. Avoid repeating the entire column sweep on every click or unrelated status screens.

For a reproducible historical comparison, use the Portuguese simulator's default meeting, select `Drop3D`, press PWR seven times from Meetings and hold BOOT to leave. Tally the two masks once per short scan at the host's `0x24` write, after `0x26` has supplied the black plane. The simulator counts white as +1 and black as −1. Exclude regular partials and full refreshes.

| Firmware | Short pixel drives | Pixels with nonzero balance in the drop column |
| --- | ---: | ---: |
| [v1.5.0](https://github.com/raphaelbs/tintinha/tree/v1.5.0) | 826,123 | 8,477 |
| [v1.6.0](https://github.com/raphaelbs/tintinha/tree/v1.6.0) | 418,804 | 0 |

These counts depend on those exact poses, text and menu items. Use the per-pixel invariant for future artwork. The counts cannot establish a battery saving or a physical refresh rate.

Keep the voltage settings and bounded cleanup policy intact when editing motion. This driver writes its volatile waveform table with `0x32`. The simulator rejects `0x30`. See [InkBoy's implementation notes](https://github.com/kuslota/InkBoy/blob/main/docs/how-it-works.md) and the [panel caveat in SETUP](../../../../SETUP.md#menu-effects).
