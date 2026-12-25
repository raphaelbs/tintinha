# Pulse balance and residual ink

The current panel is the Waveshare ESP32-S3-ePaper-1.54 V2 with an SSD1681 controller. Read `Panel` in `lib/epaper154/src/epaper154.h`, which moves the ink, and `closeMenuDisplay` in `src/ui.cpp`, which decides when, alongside the independent model in `lib/epaper154/sim/GxEPD2_BW.h`.

## Localize the failure

1. Reproduce the same button sequence, including direction, interrupted taps and exit path. Compare the final PBM with a clean render of the same status, language, battery and reminder state.
2. If the pixels differ, inspect `viewHash`, `shownKnown`, the last composed frame and the two masks. A set bit is white in the firmware buffer and black in exported PBM files. The simulation checks buffer equality at hibernation.
3. If the pixels match but a photo shows a rim, inspect how often individual pixels reverse while the shape moves. A clear center and dark edges above and below a drop were the useful clue in the original report. A normal full refresh left a trace, while moving a list selection through the area cleared it.
4. If commands also balance, report what remains uncertain. A simulator cannot measure pigment movement, panel variation or retention. Suggest turning off **Settings → Screen & sound → Animations** if marks persist. Avoid repeated rapid cycling on a visibly affected display.

## Separate navigation from exit

The v1.6.0 field report confirmed that the drop outline cleared **on exit**. On the same badge, one step from **Reuniões** to **Sincronizar agora** left copies of the moving caption and parts of the icon **inside** the menu. Test these two moments separately. A cleanup at exit cannot change what a stationary user sees after a tap.

The first step now goes to Wi-Fi. Compare `drop3d-main-0.pbm`, the five `drop3d-main-1-next-*.pbm` poses and `drop3d-main-1.pbm` in order. In Portuguese on v1.6.0, 2,462 pixels in the caption area (`x ≥ 87`, `y = 20..180`) start white, turn black for exactly one pose and finish white. This counts exposure to short reversals. It cannot predict the number of visible marks.

When testing a remedy, keep the same origin, six targets, labels, impact and final frame for a fair comparison. Track both polarities, any extra settling scans, which pixels they touch and whether another key interrupts them. Test isolated taps, rapid taps, long Plic, both carousels and timeout. Check readability on the real panel after **one step**, after a rotation and after exit.

## Check for a flash after landing

On v1.7.0, stepping from **Battery** to **Exit** and then **Meetings** reproduced a flash on the badge. The drop landed correctly, several earlier positions appeared together, then the display cleared. The same thing could happen on the last tap of a burst. The six exported poses and the settled image all looked correct.

The v1.7.0 cleanup briefly drove pixels that had returned to their original color back toward the midpoint. Those pixels traced the path of every passing label and outline. The net pulse count still balanced. Keep the landing as the only target while the remaining pulses finish, including after an interrupted animation.

The old `checkDropTrail` even required the extra reversals. Use the user's expected behavior as the reference. Run the instrumented mock against the affected driver in an isolated source tree with matching menu data. The Portuguese v1.7.0 **Meetings → Wi-Fi** fixture first diverges at scan 7. The count depends on the artwork and labels. Check for any wrong pixels instead of matching a historical count.

## Read a scan replay

For a quick reproduction, use [Frames in the browser](simulator.md). Freeze the suspect scan before changing the ghosting slider. The recorded target must stay fixed. Use the native replay for the independent drawing, controller target and per-pixel drive comparison.

Run `bash test/simulate.sh "$screens"`. The same checks run without a directory in Release. The optional `motion.html` opens at the first failing scan if one was recorded. Exporting a replay preserves the failing exit status.

| Observation | Where to look |
| --- | --- |
| Drawing is wrong | Check label bounds, clipping, the source view and motion direction. Two matching columns can both show a drawing bug. |
| Controller differs from the drawing | Inspect the two masks at the reported scan and the last known frame. The mock applies the black and white planes together on refresh activation. |
| Both images jump after landing | The drawing itself changed again. Inspect the pose loop and interruption logic. Compare with a separately rendered destination in `checkLanding`. |
| Gray pixels while settling | Some pixels still need pulses. They should keep moving toward the final image and reach an endpoint by HOLD. The gray scale shows the signed pulse model, with no calibration to pigment density or camera exposure. |
| Ordinary partial leaves a mark | Check `renderSwap` or `present` against a clean full render. The mock checks that exactly the changed pixels are driven. Verify that selection changes leave the title, battery and dialog text fixed. |

For the seven-item menu, inspect **Battery → Exit → Meetings** in `rapidMenuTaps`. The sixth Plic lands on Exit and a separate tap wraps to Meetings. Check both directions in Settings. For confirmations, test cancel, timeout and acceptance from the actual last choice. If a sync changed the calendar while a dialog opened, expect a fresh status on dismissal.

On hardware, distinguish a brief flash that disappears from a faint mark that survives a pause. Look at a stationary label after one step, the final rapid tap, the reverse step, and the status screen after exit. Record the build, button sequence and affected region. Use the first frame of a recurrence in a video to identify the phase. End a test if a persistent mark appears.

## Count pulses, poses and refreshes separately

- `epaper154::SHORT` selects a single short scan in this driver. Six target poses can require another three settling scans and a final all-HOLD scan. A queued press can skip ahead. Keep the final HOLD and stop driving settled pixels.
- A full black-to-white transition takes four short pulses, `PULSES` in `epaper154.h`. A video of a badge showed one pulse going about 80% of the way, two 95% and four all of it. With `p` outstanding, the pixel has received `4 - p` pulses. Reversing takes exactly that many back. After the first reverse pulse `3 - p` remain.
- For example, a pixel driven black once has three pulses pending. If the next pose wants white, send one white pulse and stop. Restarting a four-pulse countdown on each reversal accumulates an imbalance.
- In `sendMasks` the black and white masks are mutually exclusive. Pixels with neither bit set hold. The host driver models each pixel independently on a scale of 0 to 8. Keep this oracle independent of the packed counter implementation.
- For a closed cycle the sum of signed short pulses must be zero **per pixel**. A screen-wide sum can hide opposing errors. For an open transition compare the drive with the change between its endpoints. Keep normal list and full refreshes separate from short-scan measurements.

## Test the exit and interruptions

Use `dropGhosting` to check two complete rotations in both directions and a tap interrupted by a reverse hold. Inspect `board.scans` for target frames, `board.holds` for burst boundaries and `board.netDrive` for the signed balance. A new effect should cover both ordinary input and early termination.

On exit, `closeMenuDisplay` turns the whole panel black once with `epaper154::WHOLE` and leaves it powered. Only pixels that were not black yet are driven. One that is black in both the menu and the status keeps the weaker drive of the menu, so look for a tone difference inside black areas on a badge. `render` then draws the status over the black with a second partial at the same strength, so the waveform table loads only once. The ink covers the drop column, the captions, list selections and the button labels alike, with animations on or off. If a full refresh is due after `CLEAN_AFTER` changes, the status uses it, still after the ink, because a full refresh alone once left the rim of the drop. Until v1.12.0 the exit swept just the icon column, powered the panel off and did two full refreshes, one of them only to blank it. The independent `checkMenuExit` verifies the black frame and the status after it. Exercise **Exit**, held Ploc, timeout and turning off **Animations** inside Settings.

Inside the menu, `presentScreen` inks the panel when another screen replaces the current one or a long list wraps around, but not for a cursor step or when a click is waiting. After a carousel step, `cleanCarousel` blinks the panel once when the button labels leave. Do not ink only the pixels that moved: every old caption would show up again for a moment, like the v1.7.0 flash. `menuTraces` covers both. Avoid inking the whole panel on every step or unrelated status screens.

For the historical comparison below, use the matching tagged simulator's default Portuguese meeting, select `Drop3D`, press Plic seven times from Meetings and hold Ploc to leave. Tally the masks once per short scan. The old mock updated at the `0x24` write after `0x26` supplied the black plane. The current mock waits for the refresh control `0x0C` and activation `0x20`. Count white as +1 and black as −1. Exclude regular partials and full refreshes.

| Firmware | Short pixel drives | Pixels with nonzero balance in the drop column |
| --- | ---: | ---: |
| [v1.5.0](https://github.com/raphaelbs/tintinha/tree/v1.5.0) | 826,123 | 8,477 |
| [v1.6.0](https://github.com/raphaelbs/tintinha/tree/v1.6.0) | 418,804 | 0 |

These counts depend on those exact poses, text and menu items. Use the per-pixel invariant for future artwork. The counts cannot establish a battery saving or a physical refresh rate.

Keep the voltage settings and bounded cleanup policy intact when editing motion. This driver writes its volatile waveform table with `0x32`. The simulator rejects `0x30`. See [InkBoy's implementation notes](https://github.com/kuslota/InkBoy/blob/main/docs/how-it-works.md) and the [panel caveat in SETUP](../../../../SETUP.md#menu-effects).

## Black that fades by itself

The first power-up after a full refresh takes 30% (left) to 60% (right) of the ink from every black pixel that is not driven. It happens once and later updates do not make it worse. `Panel::seat` drives all black pixels in the first update after a full refresh, and `State::looseInk` remembers it through deep sleep. The mock panel fails if an update forgets it. When text looks pale on a badge, check this before the waveform.
