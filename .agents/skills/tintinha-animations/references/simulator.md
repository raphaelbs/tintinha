# Reproduce a transition in the browser

## Establish the input

1. Record the firmware version below the badge, browser, scenario, time, input method, animation preference and steps. If a new scenario changes the result, check the saved language, title visibility, meeting choices, weather and inactive hours. Save current evidence before clearing settings.
2. Use [the public simulator](https://raphaelbs.github.io/tintinha/simulator.html) for a released version. For local changes use [Build and test locally](../../../../web/README.md#build-and-test-locally). Compare the version printed on the page with the version under **Info** in the actual badge menu.
3. Use **POWER** or **P** for a tap, a burst or a long reverse step. Hold **BOOT** or **B** to leave the menu. Keep the browser active so it can sample real-time button edges. The worker serializes synthetic contacts and releases past the firmware's 20 ms debounce window.
4. Pause the clock for a menu transition. For an alert, choose **Play**. Fast playback approaches each alarm at the selected speed and returns to 1× through the wake. A manual time jump moves directly to its destination. Verify the alarm timestamp in a native scheduling test as well.

## Read the frame inspector

Open **Frames** after the interaction. Scrub the 200 most recent refreshes and use **Previous frame** and **Next frame**. Record the first wrong image and the first drawing after landing. A held selection is a snapshot. Use **Go live** before reproducing another step.

- **Ideal** decodes the exact 5,000-byte GFX image. Its bits are most significant first, one for white. PBM uses the opposite polarity.
- **E-paper** uses the model's transmitted drive levels and a separate residual image. Change the slider without changing the selected frame. At zero, intermediate 0–8 pulse levels can still look gray. The native controller model numbers the bits in reverse order within a byte. See `pulses[i ^ 7]` in [panel.js](../../../../web/site/panel.js).
- **Hold** should be stable after a short drive burst. A clean hold cannot rule out an earlier flash. Compare the very first settled destination with every subsequent target, then check the menu exit separately.
- **Partial refresh** updates changed pixels. A **Full refresh** discards the simulated residual image. Check physical traces on the same panel wherever possible.

A target mismatch points to the two controller masks. Wrong content in Ideal points to drawing, selection or layout. A difference visible only as the slider rises is an estimate of optical risk. Follow [Pulse balance and residual ink](ghosting.md) with the independent native replay. Keep assertions in C++ for every firmware regression.

## Cross-check the implementation

The worker supplies peripherals. Keep screen decisions in `src/`. Use the native and Emscripten builds of the same sources and English host captures. [web/test.cjs](../../../../web/test.cjs) compares all 40,000 pixels on the morning, reminder, five-tap and reverse screens. It checks actual reminder PCM, keyboard and touch input, offline wakeups and both OTA choices. Rebuild after changes to shared stubs, including Arduino headers used by external GFX libraries.

For BOOT while awake, the native run saves the sync frame of every drawing as `sync-scene-*.pbm`. In the browser, step through the first poses in **Ideal**. The calendar drawing should be complete in the first one, with only the sync icon moving after it. The previous picture returns when the sync ends.

For inactive BOOT, check **Sleeping** and **Late-night reminder**. The calendar and crescent are in the native sprite. Once the late-night reminder is due she is awake, so expect her usual sync bubble. The bubble is a separate standard component. Check the two partial updates on a stable free screen, then try Wi-Fi failure and a reminder boundary. For changes to the timeline, compare the 09:45 scene's nine-pixel meeting with the native `agendaTest::shortMeetings` fixture. Validate each of the six languages if text, menus or bubbles change.
