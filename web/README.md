# Tintinha in the browser

The site has two pages. [The start page](https://raphaelbs.github.io/tintinha/) introduces Tintinha in 3D. [The simulator](https://raphaelbs.github.io/tintinha/simulator.html) lets you change her calendar, the clock, the weather and more.

## The start page

- **The names around her** open a closer look at the screen, the buttons, the back and the inside.
- **Spend a day with her** plays six scenes, from morning to bedtime, with sound. In the first one Tintinha introduces Rabisco, the little bird. The strip along the bottom fills until the next scene. Turning or zooming the badge pauses it.
- **Play with her** connects Plic and Ploc to the firmware. Use their labels, the buttons on the model or the **↑** and **↓** keys.
- Scroll, pinch, double-click or press **+**, **-** and **0** to zoom. **Back**, **Esc** and the name at the top return to the start.

The firmware draws every screen in the visitor's language when the page opens, so the scenes follow each release. [takes.js](site/takes.js) keeps one badge awake to play with and wakes others in turn to pose for the scenes. [home.js](site/home.js) holds the scenes and the text, [figure.js](site/figure.js) the camera, light and labels, and [rooms.js](site/rooms.js) the desk around her at each time of day. Rabisco, the little bird, sings the alerts there: `birdsong` in a scene picks his ringtones. [rabisco.py](rabisco.py) generates the shape of his body. Without WebGL the page shows a picture and **Play with her** opens the simulator.

## The simulator

[Open the simulator](https://raphaelbs.github.io/tintinha/simulator.html) on a phone or a computer. The clock starts paused at **09:45** on a Monday. The two calls are fictional. You can try the badge without setting up Wi-Fi, a Google account or a calendar.

The simulator uses the [Gotinha Direta case](../docs/case/). Tap the upper orange button (**Plic**, a falling drop) or the lower one (**Ploc**, the drop landing in water). On the board they are BOOT and PWR. Their jobs change with the screen, so each label shows what a tap does right now, from **Menu** and **Sync** to **Next** and **Select**. The lines and labels respond to the same taps and long presses. Enlarge the display for a closer look. Both keys stay available.

## Try a few minutes on the badge

1. Choose **60×** and press **Play**. At 09:50 the ten-minute reminder should sound. The clock speeds up between RTC alarms and runs in real time while the badge is awake. Use **+1m**, **+15m** or **+1h** to jump straight to a later state. A jump can skip alerts.
2. Choose **Overlapping calls**. Tap **Ploc** twice to finish one call early. Tintinha keeps her headphones on for the other call.
3. Choose **Sleeping** and tap **Ploc**. Watch the calendar appear in the hammock. In **Late-night reminder**, switch off Wi-Fi in **Device** and advance five minutes to hear the cached alert.
4. Choose **Firmware update** and tap **Ploc**. Tintinha peeks at her calendar, then asks about the new version. Tap **Ploc** again to **Install** and watch the drop fill up, or tap **Plic** first for **Not now**. The version is fictional and the badge returns to its original firmware after a mock restart. Nothing is downloaded or flashed.
5. Tap **Plic**, then tap it five more times in quick succession. From **Meetings**, five taps land on **Battery**. Open **Frames** and step backward through the last motion.

## Turn the case in 3D

The badge opens as a 3D model. Drag to turn it and scroll or pinch to zoom. The arrow keys, **+** and **-** work too when the model has the focus. The firmware draws on the display of the model. Tap an orange button or its label, which follows the button as the model turns. The expand button shows the exact pixels of the display. Browsers without WebGL keep a flat picture with the same two buttons.

- **Closed** shows the assembled badge.
- **Open** swings the back away to show the battery, speaker and wiring.
- **Exploded** separates every part. The slider sets the distance. Tap a part or its name to find out what it does.
- **What you reuse** starts with the original white case, takes it off and moves the same parts into the drop. Drag the slider to go back and forth.

A [direct link](https://raphaelbs.github.io/tintinha/simulator.html#3d) opens the **Case** tab, which lists what you reuse and what you print, with a link to each file.

## Controls

| Input | Status screen | Menu |
| --- | --- | --- |
| Tap Plic or press **↑** or **B** | Open menu | Next item |
| Hold Plic, **↑** or **B** | Enter USB mode, then tap either button to leave | Previous item |
| Tap Ploc or press **↓** or **P** | Sync when free or ask to end a meeting | Select |
| Hold Ploc, **↓** or **P** | The same on release | Go back |

Tap the clock to set the date and time. The demonstration uses the same local civil time in every browser. Edit a meeting under **Agenda** to change its start and duration or delete it. You can add up to 48 meetings. **Device** controls the weather, time of day, battery, charging, connectivity, calendar errors and update offers. Each scenario starts with two made-up days of battery history that end at the selected charge, so **Battery** and **Info** have something to show. The remaining time shown there is not a measurement of a real badge. The status screen rounds battery levels to the nearest 5%. The badge's language determines its holiday calendar.

The page and a new badge start in the first of your system's languages that the badge speaks: English, Portuguese, Spanish, French, German or Chinese. The page also follows the light or dark colors of your system. Changing the language on the badge does not change the page.

The demo starts with weather, animation and two reminders enabled and automatic installation off. Sound is on, and the browser lets it play after your first tap or key. The [physical badge defaults](../SETUP.md) differ. Exit the menu to save badge settings in this browser. A fresh preset replaces the calendar and clears early finishes. Reloading starts the morning again. **Reset** also clears the saved settings.

## What the simulator runs

[build.sh](build.sh) compiles the firmware and its Arduino display and font libraries to WebAssembly with [Emscripten](https://emscripten.org/). The [worker](site/worker.js) calls the actual `setup()` for each wake. [Asyncify](https://emscripten.org/docs/porting/asyncify.html) lets C++ pause for button edges, panel waits and sleep without blocking the page. The original code chooses which meetings to show, schedules alarms, draws every pixel, handles menus and generates the 32 kHz audio.

[bridge.cpp](bridge.cpp) and the [shared test peripherals](../test/sim/) provide the RTC, GPIO, flash, battery, I²S output and network fixtures. A fictional phone submits the QR setup forms locally. Wi-Fi networks, city lookup, weather, calendar and update responses are simulated. The browser loads the site assets, including fonts, from the same origin. No credentials are needed. The browser build excludes `src/networks.cpp` and its optional secrets file.

The [case render](site/gotinha.webp) comes from the printable parts. Its 1080 × 1440 image represents a 54 × 72 mm view. A 27 mm display begins at (11.25, 26) mm from the upper left. The live canvas fits that opening. This flat view stands in while the 3D model loads and when there is no WebGL. The [pressed keys](site/gotinha-keys.webp) cover only the two caps, so pressing a button leaves the firmware drawing untouched.

The [3D model](site/case.glb) was exported from the same CAD, in millimeters, with one node per part. The board and the white case are simplified shapes. [model.js](site/model.js) loads it for both pages with a trimmed copy of [three.js](https://threejs.org/) 0.180.0 after the page starts, so the simulator itself does not wait for either. To update the library, install that version with esbuild 0.25.9 and bundle the [list of exports](three.entry.js):

```bash
npx esbuild web/three.entry.js --bundle --format=esm --minify --legal-comments=inline --outfile=web/site/three.js
```

### Translate the page

Write new text in English in [index.html](site/index.html) or [simulator.html](site/simulator.html), or wrap it in `t('…')` in a script. Then add the same English text as a key to each `site/lang-*.js` file. The browser test fails when a key is missing. If one English word needs two translations, set a different key with `data-key`.

### Inspect a transition

The canvas is always 200 × 200. The expand button magnifies it. **Frames** keeps the most recent 200 refreshes. Drag the slider or step with the arrow buttons to hold a frame. **Go live**, a badge press or another tab returns to the latest image.

- **Ideal** shows the original one-bit GFX buffer. Each bit is white when set.
- **E-paper** shows the ink of each pixel as it answers to the controller's pulses. The numbers come from [a video of a real badge](#where-the-ink-comes-from). At **×1** the slider shows what stays behind as the video did. Higher values exaggerate it, without changing the recorded scan.
- **Full refresh** resets the ink. **Partial refresh** drives changed pixels. **Short drive** records one animation scan. **Hold** ends the burst after settling. A full refresh after startup takes 2065 ms, a partial one 379 ms and a short scan 57 ms, as on the badge. Reduced motion suppresses the simulated flash.

The inspector checks the mask-derived target against the firmware drawing. For a reproducible failure, record the scenario, time, firmware version, settings, button sequence and first affected scan. Check the [native pulse replay](../SETUP.md#testing-before-a-push) as well. Optical retention, contrast, real button latency, volume and battery life require measurements on a physical badge.


### Where the ink comes from

The model is in [`lib/epaper154/sim`](../lib/epaper154/README.md). **Settings → Screen & sound → Test screen → Ink** draws patches after a known number of short pulses. We filmed it on one badge, at room temperature, and measured each patch against the paper around it.

| Short pulses in a row | White to black | Black to white |
| ---: | ---: | ---: |
| 1 | 82% of the way | 74% |
| 2 | 96% | 92% |
| 3 | 98% | 95% |
| 4 or more | 99% | 95 to 97% |

- After 12 cycles of drawing and clearing the same squares, nothing was left that the camera could tell from the paper, with partial refreshes or short pulses.
- The first power-up after a full refresh took 30% of the ink from black pixels at the left edge and 60% at the right, if nothing drove them. The firmware now drives them again, and the simulated panel fails if it doesn't.

This is one panel, one temperature and a phone camera. Cold slows the ink down. Film another badge before trusting small differences.
### Compare two videos

**Test screen → Real screens** shows the same content with the same pauses on every badge and in every version, so two videos of it can be measured against each other.

```bash
bash test/simulate.sh /tmp/screens pt   # in the language of the badge
python3 test/panel_video.py video.mp4 /tmp/screens --frame 4 --out /tmp/new   # read the four corner marks from the picture
python3 test/panel_video.py video.mp4 /tmp/screens --corners 172,350 583,326 606,759 147,744 --out /tmp/new --against /tmp/old
```

It finds each screen in the video, evens out the light and prints how dark the ink is and how much trace is left. `sheet.png` puts the simulator, the old video and the new one side by side. Part 1 fades on purpose, the way it did before v1.16.0, so every video has its own reference. Keep the phone still, close and without flash. Two simulated videos with different noise agreed within one point. Traces are measured only where one of the three cards was empty, since those show the light and the shadow of the case.

The first real video, of v1.17.0, reads the same as the simulator. Black that nobody drove kept 75, 64 and 53% of its ink from left to right (77, 66 and 56% simulated), and all of it with the fix. Two rounds of the menu left a trace of 7% behind the moving labels, and 1% once the panel had blinked. Noise alone gives 10 to 15 in the last column of the script, so look at the pictures before trusting a small difference there.

## Build and test locally

Use Bash, Python 3, PlatformIO, GCC, G++, Node.js 22 and an activated [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) at version 7.0.5. Run from a clone with its release tags. The commands below use the same version for both simulations and keep dependencies and outputs under `.pio`.

```bash
export PLATFORMIO_LIBDEPS_DIR="$PWD/.pio/libdeps"
export PLATFORMIO_BUILD_DIR="$PWD/.pio/build"
export FW_VERSION="$(git describe --tags --abbrev=0 --match 'v[0-9]*' | sed 's/^v//')+dev"
pio run -e epaper154
bash test/simulate.sh .pio/screens-en en
bash web/build.sh .pio/pages
npm install --prefix .pio/browser --no-save --ignore-scripts playwright@1.64.1
export NODE_PATH="$PWD/.pio/browser/node_modules"
.pio/browser/node_modules/.bin/playwright install chromium
node web/test.cjs .pio/pages .pio/screens-en
node test/portal.cjs .pio/screens-en
python3 -m http.server 8000 --bind 127.0.0.1 --directory .pio/pages
```

Open [localhost](http://127.0.0.1:8000/). Serving the folder over HTTP lets the worker load the WebAssembly module. Set `BROWSER` to a compatible Chromium executable to reuse an existing browser. The [Playwright test](test.cjs) serves the compiled site at a project subpath, exercises mouse, keyboard and touch, compares complete 200 × 200 drawings and reminder samples with the English native captures, and checks for unexpected requests. Supply a live site URL with a trailing slash instead of the folder to verify a deployment. Match `FW_VERSION` and native captures to the published tag first.

## Publication

[Simulator](../.github/workflows/pages.yml) runs for changes to the browser code, simulation tests or its workflow on `main`, and after a successful [Release](../.github/workflows/release.yml). It compares firmware inputs with the latest reachable release tag. A mixed push waits for the new tag. The deployment job publishes only the static site after the browser checks pass. Changes confined to the simulator do not ship firmware.

The site bundles [Figtree](https://fontsource.org/fonts/figtree) and [Tiny5](https://fontsource.org/fonts/tiny5) under their respective [Figtree](site/fonts/figtree-OFL.txt) and [Tiny5](site/fonts/tiny5-OFL.txt) SIL Open Font Licenses. It also bundles three.js under the [MIT License](site/three-LICENSE.txt). The badge artwork comes from [Quintal](../art/quintal/README.md).
