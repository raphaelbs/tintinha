# Tintinha setup

## 1. Calendar relay (Google Apps Script, ~5 min)

1. Open <https://script.google.com>, signed in with your work Google account, and click **New project**. Name it "Tintinha".
2. Replace the contents of `Code.gs` with [`relay/Code.gs`](relay/Code.gs).
3. Left sidebar: **Services (+)**, pick **Google Calendar API**, click **Add**.
4. Pick `createToken` in the function dropdown and click **Run**. Google asks for permission to read your calendar: allow it. Copy the `TOKEN = ...` line from the execution log.
5. Optional: run `testRelay` to see exactly what the badge will receive.
6. **Deploy → New deployment → Select type: Web app**
   - Execute as: **Me**
   - Who has access: **Anyone**
   - Click **Deploy** and copy the **Web app URL** (`https://script.google.com/macros/s/.../exec`).
7. Test it from PowerShell (replace both parts):
   ```powershell
   curl.exe -sL "https://script.google.com/macros/s/DEPLOYMENT_ID/exec?t=TOKEN"
   ```
   You should see `{"now":...,"tz":...,"ev":[...]}`.

**If "Anyone" isn't offered** (some Workspace admins only allow "Anyone within <company>"): the badge can't sign in to Google, so it would get a login page. The badge's screen then shows "Got HTML: check access". Ask your admin, or use the shared-calendar route below.

### Alternative: share your work calendar with a personal Gmail

1. In Google Calendar on your work account: **Settings → your calendar → Share with specific people → Add**. Enter your personal Gmail and choose **See all event details**.
2. Do all of section 1 signed in with the **personal** account.
3. Also add a script property: **Project Settings → Script properties → Add**, with name `CALENDAR_ID`. The value is a comma-separated list of calendars:
   - `primary,you@work.com` reads **both** calendars, personal and work, merged. A meeting that's on both shows once.
   - `you@work.com` reads only the work calendar.
   - With no property, it reads only the personal calendar.

   If a calendar can't be read (not shared yet, or a typo), the relay skips it and reports `"warn"` in its reply. `testRelay` shows it in the log.

Your company may block sharing outside the domain. If you can only share free/busy, the badge still works, but every meeting shows as "(no title)" and declined meetings can't be filtered out.

**Privacy:** anyone who has the URL *and* the token can read the times and titles of your next week of meetings. Keep both private. To revoke access, run `createToken` again, which issues a new token, then update the badge. To leave titles out entirely, turn off **Show titles** in the badge menu. The relay still sends titles so you can pick meetings in the menu.

After you edit `Code.gs`, use **Deploy → Manage deployments → Edit → Version: New version**, so the same URL keeps working.

## 2. Firmware

For badges running **v1.2.1 or later**, use **Menu → Settings → Updates → Check now** to install the latest [Tintinha release](https://github.com/raphaelbs/tintinha/releases/latest) over Wi-Fi. Your settings stay on the badge. The USB steps below are for initial setup or recovery.

1. Edit `include/secrets.h`. It's already there with placeholder values; if it's missing, copy `include/secrets.example.h`. Fill in:
   ```c
   #define WIFI_SSID "your-wifi"
   #define WIFI_PASS "your-password"
   #define CALENDAR_URL "https://script.google.com/macros/s/DEPLOYMENT_ID/exec?t=TOKEN"
   ```
   Use a 2.4 GHz network: the ESP32-S3 has no 5 GHz radio.
2. Put the badge in **USB mode**: press **BOOT** and keep holding it for about a second. The screen says "USB mode" and the badge stays awake for 60 s.
3. Flash it:
   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -t upload
   ```
   If the board isn't found, unplug USB, hold BOOT while plugging it back in, and run the command again.

When you flash with **new** values in `secrets.h`, the badge copies them once into its saved networks and calendar link. You don't need it after that: you can change both from your phone (next section), with no reflashing.

## 3. Wi-Fi: adding a network from your phone

The badge keeps up to 6 networks in flash. When you move somewhere new, it scans once and joins the strongest saved network in range. After that it goes back to the fast reconnect.

1. Press **PWR**, then go to **Menu → Wi-Fi → + Add network**.
2. The badge shows a QR code. Scan it with your phone's camera to join the badge's own small Wi-Fi (`Badge-XXXX`, with a new random password each time).
3. A setup page opens on the phone. If it doesn't, go to `http://192.168.4.1`. Pick the network, type its password and tap **Save**. You can also paste a new **calendar link** there.
4. The badge tests the connection and shows the result. Press any button.

To delete a network: **Menu → Wi-Fi**, select it, then choose **Forget**. Setup gives up after 5 minutes, and any button cancels it.

**Tip:** save your **phone's hotspot** as one of the networks. It's the fallback wherever the Wi-Fi has a login page (hotels, airports) or asks for a username (corporate networks), because the badge can't handle either of those.

Saved passwords are stored unencrypted in the board's flash. Anyone holding the badge with a USB cable could read them.

## 4. Using it

Every screen has a **status bar** at the top, like a phone:
- **Left:** four signal bars. Filled means the calendar is in sync; outlined means offline. **zZ** means the badge is in deep sleep. **Syncing...** replaces it as soon as a button wakes the badge, and only those pixels change: no full-screen flash. In menus, the menu's name appears here instead.
- **Right:** battery percentage and icon. A **⚡** appears when the USB cable is connected to a computer. It shows **USB** when there's no battery.

**Awake or asleep?** The badge only draws the status screens (Free, In a meeting) right before deep sleep. So whenever you see one with **zZ**, it's asleep. The small **green LED** is on only while it's awake: syncing, redrawing, or in the menu.

**About the battery %:** the board has no fuel gauge, and the charger chip's status pin isn't connected to the ESP32. The percentage is estimated from the battery voltage, so it's approximate, about ±5%.
- **On battery:** the badge ignores small upward jumps, which are measurement noise, so the number only goes down.
- **Self-calibrating scale:** the percentage comes from the battery voltage, on a scale the badge learns by itself. 100% is the resting voltage it sees right after a long charge (3 h or more on the cable), and 0% is the lowest voltage it saw before the battery last ran completely flat. It starts from typical Li-ion values (3.40-4.15 V) and gets closer to your cell after each full charge and each time the battery runs out. **Menu → Info** shows the current scale and, on battery, the measured "Lasts" estimate.
- **On the cable:** the charger charges at 0.2 A. A full charge from empty takes about 5-6 hours with a typical 1000 mAh cell, and the board's own charge LED goes off when it's done. The ⚡ only shows when the cable goes to a computer; a wall charger also charges, but the board can't detect it.
- **Calibrating:** leave it charging overnight; it should then read 95-100%. If it stays lower, tell me the voltage under **Menu → Info**, and we'll add a correction factor.

| Screen | Meaning |
|---|---|
| **Free** + next meeting | Not in a meeting that alerts |
| **IN A MEETING** (inverted) | In a meeting you chose to be alerted about, with its end time |
| **Can't sync** + reason | No calendar data yet (Wi-Fi, URL or access problem) |
| `! offline since 13:32` | Showing cached meetings; sync has failed for more than 2 h |

**Buttons while it sleeps**
- Tap **BOOT** during a meeting to finish it early. At other times a tap syncs the calendar. Hold **BOOT** for about 1 s to stay awake for flashing.
- **PWR**: open the menu.

**In the menu**
- The top bar shows the installed firmware version beside the battery on both **Menu** and **Settings**. Viewing it works offline.
- PWR (bottom) short = down, PWR long = up.
- BOOT (top) short = select or toggle, BOOT long = back.
- The menu closes by itself after 45 s.

| Menu item | What it does |
|---|---|
| Meetings | Next 7 days. A checked meeting switches the badge to "In a meeting". A recurring meeting shares one choice for the whole series. |
| Sync now | Fetch the calendar right away |
| Wi-Fi | Saved networks, with the one in use marked. **+ Add network** opens the phone setup; select a network to forget it. |
| Settings → Sync → Sync every | 15, 30 or 60 minutes during work hours, or **Manual** to sync with **Sync now** or a tap of BOOT while free |
| Settings → Sync → Work starts / ends | Outside these hours it doesn't sync, but it still wakes for meetings it already knows about |
| Settings → Sync → Weekends | Keep syncing on Saturdays and Sundays |
| Settings → Which meetings → New meetings | Default for meetings you haven't chosen in **Meetings**: alert or ignore |
| Settings → Which meetings → Only me | Default for events with no other guests (focus blocks, reminders) |
| Settings → Which meetings → Shown as free | Default for events marked "Show as: Free" |
| Settings → Which meetings → Reset choices | Forget your per-meeting choices |
| Settings → Reminders → Count | Choose 0 to 5 reminders per checked meeting. Starts at 0 (off). |
| Settings → Reminders → Reminder 1, 2, … | Set each reminder to a different time, 1 to 60 minutes before the meeting |
| Settings → Reminders → Chime | Play one short note with each reminder. Turn this off for a visual reminder only. |
| Settings → Screen & sound → Show titles | Show meeting titles on the badge |
| Settings → Screen & sound → Start chime | Play a two-note chime when a meeting you chose starts, independently of the reminders |
| Settings → Screen & sound → Test chime | Play it now |
| Settings → Screen & sound → Language | English, Português (Brasil), Español, Français, Deutsch or 中文. Changes the badge's screens and the phone setup page |
| Settings → Screen & sound → Theme | **Classic** (text), **Tintinha** (an ink-drop pet whose mood follows your day) or **Door sign** (huge "COME IN" / "BUSY", readable across the room) |
| Settings → Updates → Automatic | Once a day, after a sync, install a newer firmware from GitHub Releases with 30%+ battery or on the cable. Updates wait while a reminder is imminent or visible and during meetings. |
| Settings → Updates → Check now | Look for a newer firmware right away and offer to install it |
| Settings → Updates → Version | The firmware running now |
| Battery | Chart of the charge over the last days, with time on the cable marked. A point is saved only when the badge wakes up anyway (syncs, meetings, buttons), so it costs no extra battery. The history starts over if the battery runs completely flat. |
| Info | Battery, last and next sync, meeting counts, last error |

Settings, per-meeting choices, saved networks and the calendar link are saved in flash, so they survive deep sleep, a dead battery and reflashing.

### Reminders before a meeting

For a meeting at **10:00**, open **Menu → Settings → Reminders** and press **BOOT** twice on **Count** to go from 0 to 2. The first two times are already set to **10 min** and **1 min**. The badge will remind you at **09:50** and **09:59**. At **10:00** it switches to the meeting screen as usual.

To change a time, select a reminder, use **PWR** to pick **+1**, **−1**, **+5** or **−5** minutes, then press **BOOT** to apply that step. The time in the top bar changes with each press. Times wrap between 1 and 60 and skip values in use. Hold **BOOT** to go back. To turn reminders off, cycle **Count** back to 0.

In all three themes, a bell in the top bar shows the meeting's start time. A segment below the time fills with each reminder, and the bell turns solid on the last one. The badge still shows your current availability. If reminders coincide, you hear one note and see the earlier start time. The start chime takes priority if another meeting starts at that instant.

Reminders use the meetings already on the badge, even with manual sync or no Wi-Fi. Only meetings checked under **Meetings** get reminders. Changes or cancellations take effect on the next successful sync. A reminder delayed by a sync can still sound for up to a minute, provided the meeting hasn't started.

### Finishing a meeting early

While the badge shows **In a meeting**, tap **BOOT** and release it. When **Meeting over?** appears, tap **BOOT** again to confirm. Press **PWR** or wait 10 seconds to cancel. The prompt expires when the meeting ends, even if another starts immediately. To sync during a meeting, use **PWR → Sync now**.

Confirmation removes that occurrence from the badge, even offline. The badge shows **Free** or the next meeting already in progress. Google Calendar, guests and your choices for the rest of a recurring series are unchanged. The badge remembers the last 48 confirmed occurrences by series key and start time so a sync or restart won't bring them back.

## How it saves battery

- **Waking:** the board sleeps almost all the time. The PCF85063 RTC chip wakes it for reminders and at the start and end of each meeting that alerts. These wakes use Wi-Fi only if a sync is also due.
- **Syncing:** Wi-Fi turns on only for calendar syncs. That's every 30 minutes during work hours, then once at the start of the next workday.
- **Fast reconnect:** it remembers the Wi-Fi access point and channel, so reconnecting skips the network scan.
- **Screen:** it redraws only when what it shows actually changes. The panel and the audio chip have their power cut during sleep.

## Credits

- Fast, flash-free screen updates (`src/ui.cpp`) and the codec's low-power playback setup (`src/audio.cpp`) are adapted from [InkBoy](https://github.com/kuslota/InkBoy) and its board drivers ([esp32-ws154](https://github.com/kuslota/esp32-ws154)), MIT License, Copyright (c) 2026 kuslota.
- The e-paper partial waveform table is Waveshare's 1.54" V2 table, from their [e-Paper](https://github.com/waveshareteam/e-Paper) repository.
- The ES8311 register sequence follows Espressif's `esp_codec_dev` driver, Apache License 2.0, Copyright 2023 Espressif Systems (Shanghai) CO LTD.
- Text: [U8g2_for_Adafruit_GFX](https://github.com/olikraus/U8g2_for_Adafruit_GFX) (BSD 2-Clause) with its Helvetica (Latin-1) and WenQuanYi (GB2312, Chinese) fonts.
- QR codes: [Nayuki's QR Code generator](https://github.com/nayuki/QR-Code-generator), MIT License.

## Updates over Wi-Fi

**Upgrading from Meeting Badge**

Check **Menu → Settings → Updates → Version**. Starting with **v1.2.1**, the badge looks for releases at `raphaelbs/tintinha`. Older firmware reads just the first GitHub redirect from `raphaelbs/meeting-badge` and cannot discover updates after the rename. Badges still on **v1.2.0 or earlier** need a one-time recovery using the [firmware setup steps](#2-firmware) before Wi-Fi updates can resume.

Every push to `main` that touches the firmware runs [the release workflow](.github/workflows/release.yml). GitHub builds `firmware.bin`, runs the tests and publishes the release only if both steps pass. The badge keeps its saved Wi-Fi networks and calendar link. The release build has no `secrets.h`.

The version number comes from the commit messages since the last release ([Conventional Commits](https://www.conventionalcommits.org)):

| Commit message starts with | New version |
| --- | --- |
| `fix:`, `chore:` or anything else | 1.2.**4** |
| `feat:` | 1.**3**.0 |
| `feat!:` (or the body says `BREAKING CHANGE`) | **2**.0.0 |

Changes limited to Markdown, `docs/`, the relay or `.gitignore` don't make a release.

On the badge, the new firmware goes into the spare half of the flash. It only becomes permanent once it has started, drawn the screen and gone to sleep. If it crashes before that, the badge goes back to the previous version by itself and won't try that release again. Settings, networks, meeting choices, the battery scale and the battery chart all survive an update.

Builds you flash over USB are versioned `<last release>+dev` and won't be replaced by that same release.

### Testing before a push

On Linux with PlatformIO, Bash, GCC and G++ installed, run these commands from the repository root. The simulation reuses the libraries downloaded by the build.

```bash
export PLATFORMIO_BUILD_DIR="$PWD/.pio/build"
export PLATFORMIO_LIBDEPS_DIR="$PWD/.pio/libdeps"
pio run
bash test/simulate.sh .pio/screens
```

The tests run the reminder scheduler and the badge's wake, menu, drawing and audio code with a simulated clock, calendar and peripherals. The optional output directory receives 200 × 200 PBM images. No board, calendar credentials or USB upload are needed. The tests can't measure physical button timing, e-paper ghosting, speaker volume or radio performance.

## Tintinha

Tintinha is a little ink drop. Her mood follows your calendar, battery and Wi-Fi:

| Mood | When |
| --- | --- |
| Focused, with headphones | In a meeting |
| Tired, with headphones | Third meeting in a row (gaps of 10 minutes or less) |
| Sick, with a bandage | Can't sync for a while |
| Hungry, thinking of a battery | Below 20% and not on the cable |
| Eating | On the cable and below 90% |
| On holiday | A national holiday (with a costume) |
| Asleep | Outside work hours and on weekends |
| Celebrating | Friday from 16:00 |
| Happy | 2 hours or more free ahead |
| Normal | Anything else |

She only changes when the badge wakes up anyway, plus a few extra wakes a day (start and end of work hours, 16:00, midnight and 2 hours before a meeting).

The holidays are those of the country that goes with the language: Português = Brazil, English = USA (federal), Español = Spain (national), Français = France, Deutsch = Germany (national), 中文 = China. Chinese lunar holidays come from a table that covers 2025 to 2035. Costumes: party hat (New Year), Santa hat (Christmas), carnival mask, bunny ears (Easter), a flag (civic holidays), hard hat (Labor Day), balloon, flower, crown (Reyes), red lantern (Spring Festival, Mid-Autumn) and sunglasses (other days off).
