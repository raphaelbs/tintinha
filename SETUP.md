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

Use **Menu → Updates → Check now** to install the latest [Tintinha release](https://github.com/raphaelbs/tintinha/releases/latest) over Wi-Fi. On **v1.2.1 through v1.7.0**, open **Menu → Settings → Updates → Check now**. Your settings stay on the badge. The USB steps below are for initial setup or recovery.

1. Edit `include/secrets.h`. It's already there with placeholder values; if it's missing, copy `include/secrets.example.h`. Fill in:
   ```c
   #define WIFI_SSID "your-wifi"
   #define WIFI_PASS "your-password"
   #define CALENDAR_URL "https://script.google.com/macros/s/DEPLOYMENT_ID/exec?t=TOKEN"
   ```
   Use a 2.4 GHz network: the ESP32-S3 has no 5 GHz radio.
2. Put the badge in **USB mode**: press **Plic** (the top button, marked BOOT on the board) and keep holding it for about a second. The screen says "USB mode" and the badge stays awake for 60 s. Tap either button to leave sooner.
3. Flash it:
   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -t upload
   ```
   If the board isn't found, unplug USB, hold Plic (BOOT) while plugging it back in, and run the command again.

When you flash with **new** values in `secrets.h`, the badge copies them once into its saved networks and calendar link. You don't need it after that: you can change both from your phone (next section), with no reflashing.

## 3. Wi-Fi: adding a network from your phone

The badge keeps up to 6 networks in flash. When you move somewhere new, it scans once and joins the strongest saved network in range. After that it goes back to the fast reconnect.

1. If the badge has no Wi-Fi, the top of the screen shows the Ploc symbol beside **Wi-Fi**. Tap **Ploc** (the bottom button, PWR on the board) to start. If a saved network is back in range, the badge joins it and you're done. To add a network at any other time, press **Plic** (the top button, BOOT on the board) and go to **Wi-Fi → + Add network**.
2. The badge shows a QR code. Scan it with your phone's camera to join the badge's own small Wi-Fi (`Badge-XXXX`, with a new random password each time).
3. When your phone joins, the badge says **Phone connected!** and the setup page should open by itself. If it doesn't, scan the second QR code or go to `http://4.3.2.1`. If your phone still can't reach the page, turn off mobile data and try again. Phones often prefer it over a Wi-Fi without internet.
4. Tap your network, type its password and tap **Connect**. If the badge has no calendar link yet, the page asks for it next, and you can skip it. To change the link later, tap a saved network, leave the password empty and open **Calendar link**.
5. The badge tests the connection. If it was offline, it then syncs your calendar. If the password was wrong, choose **Try again** to go back to the QR code. The page opens on the password of the same network.

To delete a network: **Menu → Wi-Fi**, select it, then choose **Forget**. Setup gives up after 2 minutes without a phone, or 5 with one, and any button cancels it.

**Tip:** save your **phone's hotspot** as one of the networks. It's the fallback wherever the Wi-Fi has a login page (hotels, airports) or asks for a username (corporate networks), because the badge can't handle either of those.

Saved passwords are stored unencrypted in the board's flash. Anyone holding the badge with a USB cable could read them.

## 4. Using it

The small battery readout stays in the upper right on the status screen, in the carousel and in lists. Tintinha's speech bubble shows reminders and manual sync feedback. The dots at the right edge of the carousel climb as you move through it, and the Settings carousel shows its name at the bottom.

Choose **Both**, **Percentage** or **Icon** under **Settings → Screen & sound → Battery**. A lightning bolt appears when a computer is connected over USB. With no battery, all three layouts read **USB**.

**Awake or asleep?** The small **green LED** lights up while the badge is awake, including during sync, drawing, playback and menu navigation. The screen holds the last image through deep sleep, even during a countdown.

**About the battery %:** the board has no fuel gauge, and the charger chip's status pin isn't connected to the ESP32. The percentage is estimated from the battery voltage, so it's approximate, about ±5%.
- **On battery:** the badge ignores small upward jumps, which are measurement noise, so the number only goes down.
- **Self-calibrating scale:** the percentage comes from the battery voltage, on a scale the badge learns by itself. 100% is the resting voltage it sees right after a long charge (3 h or more on the cable), and 0% is the lowest voltage it saw before the battery last ran completely flat. It starts from typical Li-ion values (3.40-4.15 V) and gets closer to your cell after each full charge and each time the battery runs out. **Menu → Info** shows the current scale and, on battery, the measured "Lasts" estimate.
- **On the cable:** the charger charges at 0.2 A. A full charge from empty takes about 5-6 hours with a typical 1000 mAh cell, and the board's own charge LED goes off when it's done. The ⚡ only shows when the cable goes to a computer; a wall charger also charges, but the board can't detect it.
- **Calibrating:** leave it charging overnight; it should then read 95-100%. If it stays lower, tell me the voltage under **Menu → Info**, and we'll add a correction factor.

| Screen | Meaning |
|---|---|
| **Free** | No checked meeting in progress or starting today in the next four hours |
| **Free until** | A checked meeting starts within four hours today. The badge shows the start time, title, duration and timeline. |
| **In a meeting** (inverted) | A checked meeting is in progress. The badge shows its end time and keeps the timeline visible. |
| **Can't sync** + reason | No calendar data yet (Wi-Fi, URL or access problem) |
| **Wi-Fi** beside the Ploc symbol, at the top | The badge couldn't join a network. Tap **Ploc** to [set up Wi-Fi](#3-wi-fi-adding-a-network-from-your-phone). With automatic sync, it also keeps retrying the saved networks by itself. **Plic** opens the menu on **Wi-Fi**. |
| **! Offline** | The last successful sync is more than two hours old. Check **Info** for the time and last error. |

**Buttons while it sleeps**
- Tap **Ploc** during a meeting to finish it early. Outside a meeting, tap **Ploc** to sync the calendar and [check for firmware](#updates-over-wi-fi), or to [set up Wi-Fi](#3-wi-fi-adding-a-network-from-your-phone) if the badge is offline. During the day, **Let me look!** temporarily replaces the greeting or countdown and Tintinha [checks a calendar](#tintinha). With animations enabled, the drop turns into two arrows. The meeting time stays visible. While a tapped sync runs, the label beside **Plic** says **Menu** and the one near **Ploc** shows two arrows.
- Tap **Plic** to open the menu. Hold it for about 1 s to stay awake for flashing.

**In the menu**
- **Menu** and **Settings** enlarge the selected icon. Dots show your position. Highlight **Info** to see the installed version below its name, even offline. It also appears beside **Updates → Check now**.
- Tap **Plic** (top) for the next item. Hold it for the previous one. Plic always climbs: the first row of a list is at the bottom and **Back** is on top. Navigation wraps at both ends.
- Tap **Ploc** (bottom) to select or toggle. Hold it to go back one level.
- Two labels on the right edge say what each button does, such as **Next** beside **Plic** and **Open** near **Ploc**. Each one ends in the symbol on the button. They cover the screen only briefly. After one second without a click they leave, and the next click brings them back. Beside a value you are changing, and in questions, only the symbol appears. Questions keep them until you answer.
- The menu closes by itself after 45 s.

| Menu item | What it does |
|---|---|
| Meetings | Next 7 days. A checked meeting switches the badge to "In a meeting". A recurring meeting shares one choice for the whole series. |
| Wi-Fi | Saved networks, with the one in use marked. **+ Add network** opens the phone setup; select a network to forget it. |
| Settings → Sync → Sync every | 15, 30 or 60 minutes outside inactive hours, or **Manual** to sync by tapping **Ploc** on the status screen while free |
| Settings → Sync → Inactive hours | Choose **Sleep** and **Wake up**. Background calendar sync pauses between these times. |
| Settings → Sync → Weekends | Keep syncing on Saturdays and Sundays |
| Settings → Which meetings → New meetings | Default for meetings you haven't chosen in **Meetings**: alert or ignore |
| Settings → Which meetings → Only me | Default for events with no other guests (focus blocks, reminders) |
| Settings → Which meetings → Shown as free | Default for events marked "Show as: Free" |
| Settings → Which meetings → Reset choices | Forget your per-meeting choices |
| Settings → Reminders → Count | Choose 0 to 5 reminders per checked meeting. Starts at 0 (off). |
| Settings → Reminders → Reminder 1, 2, … | Set each reminder to a different time, 1 to 60 minutes before the meeting |
| Settings → Reminders → Chime | Enable or mute the chosen reminder sound. Visual reminders still work when muted. |
| Settings → Reminders → Countdown | Show the minutes left. Switch off to show the reminder number and avoid extra minute wakes. |
| Settings → Ringtones → Reminders / Start | Choose, hear or mute each sound independently. |
| Settings → Screen & sound → Show titles | Show meeting titles on the badge |
| Settings → Screen & sound → Start chime | Enable or mute the chosen meeting start sound independently of the reminders |
| Settings → Screen & sound → Test chime | Play it now |
| Settings → Screen & sound → Language | English, Português (Brasil), Español, Français, Deutsch or 中文. Changes the badge's screens and the phone setup page |
| Settings → Screen & sound → Animations | Tap Ploc to turn fast menu and manual sync animations on or off. The 3D drop layout stays the same. |
| Settings → Screen & sound → Battery | Tap Ploc to cycle through Both (default), Percentage and Icon. The choice applies throughout the badge. |
| Settings → Screen & sound → Test screen → Real screens | A show for a camera, a little over a minute long. The badge goes through its menu, a list and the status by itself, always with the same content and pauses and nothing from your calendar. [Compare two videos](web/README.md#compare-two-videos) to see what a new version changed. Any button stops it. |
| Settings → Screen & sound → Test screen → Ink | Another show, with patches after a known number of short pulses, what repeated updates leave behind, fine details and the time each update takes. Use it to tune the simulator to a real panel. |
| Settings → Weather | Enable weather, see the city, correct it by QR code, locate by IP, refresh the forecast or view sources |
| Updates → Automatic | Allow a daily automatic installation after a background sync. Battery and meeting conditions apply. |
| Updates → Check now | Look for a newer firmware right away and offer to install it |
| Updates → Diagnostics | Crashes, syncs, failed updates and battery use since the last report, or since power was lost |
| Updates → Share reports | Send those numbers once a day. See [Anonymous reports](#anonymous-reports). |
| Info | Highlight to see the firmware version. Open to check the battery, last and next sync, meeting counts and last error. |
| Battery | Chart of the charge over the last days, with time on the cable marked. A point is saved only when the badge wakes up anyway (syncs, meetings, buttons), so it costs no extra battery. The history starts over if the battery runs completely flat. |
| Exit | Return to the status screen |

Settings, per-meeting choices, saved networks and the calendar link are saved in flash, so they survive deep sleep, a dead battery and reflashing.

### Reading the timeline

The drop marks **now**. The dotted line covers the past hour and the solid line covers the next four. Each small tick spans 15 minutes. A filled block matches the title and the duration in minutes. An arrow at the right edge means that meeting continues beyond the visible window. Outlined blocks are other checked meetings. Dotted blocks show meetings that ended in the past hour.

For a **20:30** call, **Free** changes to **Free until 20:30** at **16:30**. At **20:30** the panel switches to **In a meeting**. When the meeting ends, the badge goes back to **Free** unless another checked meeting is active or about to appear in the four-hour window. Tomorrow's meetings enter the timeline at local midnight at the earliest. A reminder scheduled before midnight can still sound.

Turn off **Show titles** to replace the title with a time range. The timeline follows the same choices as reminders. Uncheck an event under **Meetings** to leave it off the timeline. The badge keeps recent history in spare calendar slots across syncs. New calendar data has priority if all 48 slots fill up. A cold start begins with the events the relay returns.

### Inactive hours

Open **Settings → Sync → Inactive hours**. Select **Sleep** or **Wake up**, then use **Plic** to choose a step of one hour, 15 minutes or one minute in either direction. Tap **Ploc** to apply a step. Hold **Ploc** to go back. The interval can cross midnight. Set both times equal to disable the pause.

The default is **23:00–07:00** in the calendar's time zone. Upgrading from a custom work schedule keeps that schedule. For example, an old 09:00–21:00 window becomes an inactive interval of 21:00–09:00. The old default of 08:00–19:00 switches to the new default.

Tintinha takes a nap during this interval. Once the calendar is available, background sync waits until the next active period. **Weekends** controls automatic sync on Saturdays and Sundays separately. You can still use **Ploc** while free. Cached meetings, reminders and chimes still run, even during a nap. To silence them, use **Ringtones**.

Tap **Ploc** during a nap and [the calendar covers her face](docs/sleep-sync.gif) while the badge checks it. Her bubble changes from **Zzz...** to **...?**. The usual status returns when the check finishes, even after a failed connection. A due reminder takes over the bubble again. If a reminder has already woken her up, she says **Let me look!** as during the day. This two-step change works with animations on or off.

### Menu effects

The **3D drop** carousel shows five items at a time. The big hollow drop on the ground marks your selection. The four smaller drops above it are the next options. Tap **Plic** to bring one down, while the last one sinks into the ground. Hold **Plic** to bring that one back up. Tap **Ploc** to select it. With animations on, the drop fills, bursts and floods the screen, and the next one comes out of the ink. Hold **Ploc** to return.

Toggle [**Settings → Screen & sound → Animations**](docs/animations.png) with **Ploc**. New badges start with animations off. An upgrade keeps them off if they were disabled and uses 3D drop for any previous animation. Older **Door sign** badges keep meeting titles hidden. To show them, turn on **Show titles**.

Each animated step has up to six poses. When you tap quickly, the badge can skip to the last pose of a step. It queues up to 16 button actions in order while the panel refreshes. From **Meetings**, three taps of **Plic** highlight **Updates**, four reach **Info**, five reach **Battery** and six reach **Exit**. Tap **Ploc** to select.

A manual sync from sleep plays one short transition and keeps the arrows still while the network request runs. The calendar drawing appears with the first pose. After that only the icon and the button labels move. With animations off, the badge uses two ordinary screen updates. Either way, the labels turn solid black for a moment before the status returns. Scheduled syncs, timeline ticks and countdown ticks never play the animation.

The animations use the monochrome pulse technique described in [How InkBoy works](https://github.com/kuslota/InkBoy/blob/main/docs/how-it-works.md). The driver keeps the existing voltage settings, updates its timing table in volatile memory and holds unchanged pixels still. A full transition takes eight short pulses. If a pixel reverses after two pulses, for example, it gets two pulses back. Each step ends with an idle scan. The menu does a full refresh after 20 changes.

When the **3D drop** lands, the driver finishes moving any unsettled pixels toward the last image. The simulator checks that the controller never requests an earlier label or outline again during that step. Faint traces can still depend on the physical panel.

The button labels arrive in the same screen update as your click, so they add no refresh of their own. With animations on, they slide in with the carousel. A label is solid while it moves and gets its text at the end, so few pixels change color twice. Lists show them in one step, and so does everything else with animations off. They leave the same way in every case. Each label turns solid black where it is, then it is gone. That brief black is what keeps it from leaving a shadow. After you move in the carousel, one blink of the whole screen takes them away together with the traces of the icons.

The menu opens straight from the status screen with one partial update that drives only the pixels that differ. If the badge cannot rebuild the picture on the panel, for example after you plug in the cable, it does a full refresh instead.

The same goes for every other screen. Once the badge has drawn something it remembers it until it sleeps, so USB mode and a sync you start with **Ploc** need no full refresh, even if your calendar changed. The first drawing of a wake still gets one after a new battery reading, a cable change or a scheduled sync that changes what is on the screen. That cleans the panel from time to time, usually while you are not looking.

Leaving the menu turns the whole screen black once, then draws the status over it. That short blink is intentional. It clears the traces of the menu, because the status can stay up for hours, and takes two partial updates instead of a full refresh. This also happens on timeout. If the full refresh that follows every 20 changes is due at that moment, the status uses it.

The menu uses the same black blink when you open another screen and when you go back. Moving between items never waits for it. If you stop for a second after moving in the carousel, the screen blinks once to clear the traces of the drops and names. A tap that is already waiting comes first.

Fast e-paper updates are experimental. [InkBoy warns about image retention and possible panel damage](https://github.com/kuslota/InkBoy#readme). The long-term effect on this badge is unknown. Turn off **Animations** to disable the short animation pulses. The examples in the README illustrate the poses, and their timing can differ from a real panel.

### Weather and time of day

Open **Settings → Weather** and tap **Ploc** on **Weather** to turn it on. It starts off, including on badges upgraded from older firmware. The first lookup uses the connection's public IP address to estimate a city. You can view the city and region under **City**.

1. If the estimate is wrong, select **Change city** and scan the QR code on the badge. This joins the badge's temporary Wi-Fi hotspot. Scan the second QR code or open [the local setup page](http://4.3.2.1) if your phone does not open it automatically.
2. Enter a city, optionally followed by a comma and region. The badge closes the hotspot and uses a saved network to look up the name.
3. Pick a match on the badge with **Plic** and confirm with **Ploc**. The choice is saved separately for each network. **Locate by IP** repeats automatic detection. **Refresh** keeps the selected city and fetches a new forecast.

Tintinha combines morning, afternoon and night with nine weather conditions. The forecast's daylight flag distinguishes day from night. Noon comes from the calendar's time zone. Without a valid forecast, the morning starts at 05:00, afternoon at 12:00 and night at 18:00. The badge hides the temperature and weather symbols until data returns. Time changes the scene without adding a clock to the display.

The badge stores 24 hourly estimates. After three hours it can refresh them on the next successful calendar sync. Pending reminders and imminent meeting alerts take precedence. Changes to cached conditions wake the display without a separate Wi-Fi connection. With manual sync enabled, tap **Ploc** from the status screen while free or use **Weather → Refresh** for fresh weather data. A failed request keeps unexpired weather for the same city and leaves calendar alerts alone.

#### Privacy and sources

[IPWhois](https://ipwhois.io/documentation) sees your public IP during automatic detection. A manual search sends the entered name to [Open-Meteo Geocoding](https://open-meteo.com/en/docs/geocoding-api), which uses [GeoNames](https://www.geonames.org/export/). Forecast requests send the city's coordinates rounded to two decimal places to [Open-Meteo](https://open-meteo.com/en/docs). The badge never includes network credentials, SSIDs or calendar data in these requests. Turning off Weather stops these requests. Forgetting a network also removes its city and forecast.

Open **Settings → Weather → Sources** for the credits on the badge. Weather data from [Open-Meteo](https://open-meteo.com/) is available under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Tintinha rounds temperatures to whole degrees Celsius and groups weather codes into illustrated conditions. Wind at 32 km/h or above gets its own scene in otherwise dry, clear or cloudy conditions. The built-in forecast endpoint is for [non-commercial use](https://open-meteo.com/en/terms).

### Reminders before a meeting

For a meeting at **10:00**, open **Menu → Settings → Reminders** and press **Ploc** twice on **Count** to go from 0 to 2. The first two times are already set to **10 min** and **1 min**. The badge will remind you at **09:50** and **09:59**. At **10:00** it switches to the meeting screen as usual.

To change a time, select a reminder, use **Plic** to pick **+1**, **−1**, **+5** or **−5** minutes, then press **Ploc** to apply that step. The title changes with each press. Times wrap between 1 and 60 and skip values in use. Hold **Ploc** to go back. To turn reminders off, cycle **Count** back to 0.

The first reminder puts a bell and the minutes left in Tintinha's speech bubble. The rest of the screen still shows your current availability. If reminders coincide, you hear one alert and the bubble counts down to the earlier meeting. A simultaneous meeting start takes priority for sound.

With **Countdown** on (the default), the badge wakes briefly each minute between the first reminder and the meeting. Only the changing pixels need a refresh. The countdown itself never requests a sync or plays an extra sound. To conserve battery, switch off **Countdown**. The bubble then shows the bell and reminder number, such as **1/2**. The timeline still advances every five minutes while visible.

Reminders use the meetings already on the badge, even with manual sync or no Wi-Fi. Only meetings checked under **Meetings** get reminders. Changes or cancellations take effect on the next successful sync. A reminder delayed by a sync can still sound for up to a minute, provided the meeting hasn't started.

### Choosing a sound

Open **Settings → Ringtones**, then **Reminders** or **Start**. Browse silently with **Plic** and tap **Ploc** to check and hear a sound. Tap **Ploc** again to replay it. Either button stops playback early. The badge saves the checked choice when the menu closes.

- **Drops** plays three rising notes twice (2.3 s). This is the default reminder.
- **Call** plays two falling notes three times (about 3.5 s). This is the default at the start of a meeting.
- **Pulse** plays four groups of two short notes and one long note (5.4 s).
- **Short** restores the original single reminder note or two-note start sound.
- **Chirp** is Rabisco, the little bird, calling. The reminder is two falling peeps, three times (1.8 s). The start adds a rising one to each pair (2.6 s).
- **Birdsong** is Rabisco singing, twice. The reminder has two whistles, a trill and a falling peep (3 s). The start is longer, with rising notes before the trill and two peeps at the end (4.7 s).
- **Silent** turns off sound for just that alert type. The original chime switches control the same mute settings, and an update keeps your existing mute choices.

### Finishing a meeting early

While the badge shows **In a meeting**, tap **Ploc** and release it. The **Meeting over?** menu opens with **OK** selected. Tap **Ploc** again to confirm. Tap **Plic** to move to **Cancel**, then **Ploc** to select it. Holding **Ploc** also cancels. The prompt expires after ten seconds or at the scheduled end, whichever comes first. Moving the selection does not extend that window. Manual calendar sync is available again when the badge shows **Free**.

Confirmation removes that occurrence from the badge, even offline. The badge shows **Free** or the next meeting already in progress. Google Calendar, guests and your choices for the rest of a recurring series are unchanged. The badge remembers the last 48 confirmed occurrences by series key and start time so a sync or restart won't bring them back.

## How it saves battery

- The **PCF85063 clock** wakes the badge for meeting boundaries, reminders and optional countdown updates. A visible timeline schedules a display update every five minutes. Earlier wakes also position the timeline at the current minute. These wakes use Wi-Fi only if a sync is also due.
- **Background sync** uses Wi-Fi every 30 minutes by default, outside inactive hours on weekdays. Optional weather requests and [anonymous reports](#anonymous-reports) use the same connection. Explicit actions such as changing the city or checking for updates can turn on Wi-Fi immediately.
- **Without Wi-Fi** the badge retries after 2, 4, 8, 16 and 32 minutes, then once an hour. The first retry looks for hidden networks too. Later ones only scan for about four seconds, unless the scan sees a network without a name. The phone setup turns its hotspot off after two minutes without a phone.
- **Fast reconnect:** it remembers the Wi-Fi access point and channel, so reconnecting skips the network scan.
- **Screen:** it redraws only when what it shows actually changes. The panel and the audio chip have their power cut during sleep.

## Credits

- Fast, flash-free screen updates (`lib/epaper154`) and the codec's low-power playback setup (`src/audio.cpp`) are adapted from [InkBoy](https://github.com/kuslota/InkBoy) and its board drivers ([esp32-ws154](https://github.com/kuslota/esp32-ws154)), MIT License, Copyright (c) 2026 kuslota.
- The e-paper partial waveform table is Waveshare's 1.54" V2 table, from their [e-Paper](https://github.com/waveshareteam/e-Paper) repository.
- The ES8311 register sequence follows Espressif's `esp_codec_dev` driver, Apache License 2.0, Copyright 2023 Espressif Systems (Shanghai) CO LTD.
- Text: [U8g2_for_Adafruit_GFX](https://github.com/olikraus/U8g2_for_Adafruit_GFX) (BSD 2-Clause) with its Helvetica (Latin-1) and WenQuanYi (GB2312, Chinese) fonts.
- QR codes: [Nayuki's QR Code generator](https://github.com/nayuki/QR-Code-generator), MIT License.

## Updates over Wi-Fi

**Updates** is a main menu item, immediately after **Settings**. Highlight **Info** or open **Updates** to check the installed version offline.

- **Short Ploc press while free.** After a successful calendar sync, Tintinha checks the latest release on the same Wi-Fi connection. It requests the headers only, with a four-second network timeout per lookup. This runs on every manual sync even with **Automatic** off. If the check fails or the firmware is current, the calendar stays available without another message.
- **When a newer release is available**, Tintinha says **I got news!** and lists up to four changes since your version, including the versions you skipped. **Install** is selected and a fresh **Ploc** press accepts. Use **Plic** to switch to **Not now** and **Ploc** to select it. Holding **Ploc** or waiting 30 seconds declines too. If the list can't be downloaded, she shows the new version beside the current one and waits ten seconds. This also applies to **Updates → Check now**. A declined offer counts toward the automatic cooldown. The next manual sync can offer the update again.
- **During the download**, a drop fills up beside Tintinha and shows the percentage. The badge restarts by itself. If an update you accepted fails, the badge shows **Update failed** until you press a button or the screen times out.
- **Background sync.** With **Automatic** on, the badge can install a newer release without prompting, at least 20 hours after the last check. A short Ploc sync always uses the confirmation even when this check is due.
- **Calendar and battery priority.** A manual sync defers the offer, and background sync defers installation, during an active meeting, while a reminder is visible or when a reminder or meeting is due within a minute. They also wait below 30% battery unless charging. Pressing **Plic** during sync opens the menu first. **Updates → Check now** is available separately. A release marked as rolled back is skipped.

**Upgrading from Meeting Badge**

On v1.2.1 through v1.7.0, check **Menu → Settings → Updates → Version**. Starting with **v1.2.1**, the badge looks for releases at `raphaelbs/tintinha`. Older firmware reads just the first GitHub redirect from `raphaelbs/meeting-badge` and cannot discover updates after the rename. Badges still on **v1.2.0 or earlier** need a one-time recovery using the [firmware setup steps](#2-firmware) before Wi-Fi updates can resume.

Every push to `main` that touches the firmware runs [the release workflow](.github/workflows/release.yml). GitHub builds `firmware.bin`, runs the tests and publishes the release only if both steps pass. The badge keeps its saved Wi-Fi networks and calendar link. The release build has no `secrets.h`.

The version number comes from the commit messages since the last release ([Conventional Commits](https://www.conventionalcommits.org)):

| Commit message starts with | New version |
| --- | --- |
| `fix:`, `chore:` or anything else | 1.2.**4** |
| `feat:` | 1.**3**.0 |
| `feat!:` (or the body says `BREAKING CHANGE`) | **2**.0.0 |

Changes limited to Markdown, `docs/`, `relay/`, `.gitignore`, `news/`, `.agents/`, `.impeccable/`, `web/`, `test/` and the [Pages workflow](.github/workflows/pages.yml) skip Release. A simulator-only change can update the website without triggering OTA. When a push also changes the firmware, the website waits for the matching release tag.

On the badge, the new firmware goes into the spare half of the flash. It only becomes permanent once it has started, drawn the screen and gone to sleep. If it crashes before that, the badge goes back to the previous version by itself and won't try that release again. Settings, networks, meeting choices, the battery scale and the battery chart all survive an update.

Builds you flash over USB are versioned `<last release>+dev` and won't be replaced by that same release.

### Anonymous reports

The first time you open the menu after a calendar sync, Tintinha asks **Help improve?** Press **Ploc** on **Yes** to share one small report a day. **No**, holding **Ploc** or waiting ten seconds all mean no, and the question doesn't come back. Change your mind under **Updates → Share reports**. Badges updated from older firmware get the same question and send nothing until someone answers yes.

A report holds the firmware version and these numbers since the last one. **Updates → Diagnostics** shows a summary of them, even when sharing is off.

| Field | Meaning |
| --- | --- |
| `version` | Firmware version |
| `panic`, `watchdog`, `brownout` | Restarts caused by a crash, a hang or low voltage |
| `sync_ok` | Successful calendar syncs |
| `sync_wifi`, `sync_dns`, `sync_tls`, `sync_http`, `sync_relay`, `sync_data` | Failed syncs by category, never the error text |
| `update_failed`, `update_rolled_back` | Updates that didn't install, or crashed and were undone |
| `battery_per_day` | Battery use as a range, such as `2-5%`. Left out until measured. |

It never includes your Wi-Fi, calendar, city, time zone, language, settings or hardware address. Each report gets new random IDs that the badge doesn't keep, so reports can't be linked to each other. The time is cut to the day.

Reports go to [PostHog](https://posthog.com/) in the United States. As with any website, PostHog sees your public IP when the badge connects. The badge asks it not to look up your location. The [code that builds the report](src/telemetry.cpp) is short enough to read.

The report uses the calendar's connection after a background sync, or after a **Ploc** tap when sync is **Manual**. It waits for alerts, and a failed report never affects the calendar. Local builds, forks and the simulators have no way to send one.

### Testing before a push

The [interactive simulator](https://raphaelbs.github.io/tintinha/simulator.html) lets you try the latest published firmware on desktop and mobile. For a local branch, follow the [WebAssembly build and browser checks](web/README.md). Both simulators use the same firmware drawing functions.

On Linux with PlatformIO, Python 3, Bash, GCC and G++ installed, run these commands from the repository root. The simulation reuses the libraries downloaded by the build. Both builds pack the same [Quintal artwork](art/quintal) with the Python standard library.

```bash
export PLATFORMIO_BUILD_DIR="$PWD/.pio/build"
export PLATFORMIO_LIBDEPS_DIR="$PWD/.pio/libdeps"
pio run
bash test/simulate.sh .pio/screens
```

Use `bash test/simulate.sh .pio/screens-en en` for English captures like the ones in the README. The simulator runs the wake, menu, drawing, weather and audio code with simulated peripherals, a fictional calendar and local HTTP fixtures. The optional output directory receives 200 × 200 PBM screens, intermediate poses and mono WAV recordings from the firmware's 32 kHz audio output. `wifi-*.html` and `city-page.html` are the pages the badge serves to a phone. With Playwright installed as in [web/README.md](web/README.md#build-and-test-locally), `node test/portal.cjs .pio/screens` taps through them in a browser.

The [agenda tests](test/sim/agenda_cases.h) check the four-hour boundary, 15-minute blocks, local midnight, sync history and inactive hours. To recreate the README time lapses and screenshots, use Node.js 18 or newer and the English captures. The image packages are optional and stay under `.pio`. The renderer decodes each GIF and compares every frame with the capture. It writes to `.pio/preview` below. Omit that last argument to refresh `docs/` in place.

```bash
npm install --prefix .pio/images --ignore-scripts --no-save omggif@1.0.10 pngjs@7.0.0
NODE_PATH="$PWD/.pio/images/node_modules" node docs/render.cjs .pio/screens-en .pio/preview
```

Open **motion.html** in the simulator capture directory for a self-contained slow-motion replay. Select a transition and scrub past landing to HOLD. Compare the firmware drawing with the target reconstructed from the two controller masks. The gray image shows the per-pixel pulse model on a scale of zero to eight. Gray can be normal during settling. The model has no calibration for optical contrast.

Each partial refresh must drive exactly the pixels that changed. A motion burst must match the drawing on every scan and stay on its final image once it arrives. If the replay detects a mismatch, it opens at the first failing step and the simulator exits with an error. Before OTA publication the workflow runs these same checks without captures. It also checks for zero net drive after a complete rotation and an interrupted reversal. The tests also cover the column cleanup on exit, rapid taps, saved settings from earlier versions, 81 weather scenes, nine offline scenes, eleven holiday costumes, per-network city selection, outages, reminder timing and both confirmation choices. They require no board, calendar credentials or USB upload. They cannot measure physical button timing, e-paper ghosting, speaker volume or radio performance.

## Tintinha

Tintinha lives in **Quintal**, a little backyard shared by an ink drop and Rabisco, the little bird. Her mood follows your calendar, battery and Wi-Fi. Each of the 27 [weather and time combinations](#weather-and-time-of-day) has a separate drawing for a short break, a long break and sleep. When the forecast expires, nine time-of-day drawings leave out the weather symbols and reading.

| Mood | When |
| --- | --- |
| Focused, with headphones | In a meeting |
| Tired, with headphones | Third meeting in a row (gaps of 10 minutes or less) |
| Sick, with a bandage | Can't sync for a while |
| Hungry, thinking of a battery | Below 20% and not on the cable |
| Eating | On the cable and below 90% |
| On holiday | A national holiday (with a costume) |
| Asleep | During inactive hours, unless a reminder or meeting is active |
| Celebrating | Friday from 16:00 |
| Happy | 2 hours or more free ahead |
| Normal | Anything else |

When a sync shows on screen, Tintinha stays where she is and looks at a calendar. Every drawing has its own version of this, for each mood, costume, time of day and weather, [naps](#inactive-hours) included. The usual drawing returns when the sync ends.

The badge checks these moods when inactive hours begin and end, at 16:00, at midnight and as meetings approach. Enabling Weather adds checks when the period or cached forecast changes.

The holidays are those of the country that goes with the language: Português = Brazil, English = USA (federal), Español = Spain (national), Français = France, Deutsch = Germany (national), 中文 = China. Chinese lunar holidays come from a table that covers 2025 to 2035. Costumes: party hat (New Year), Santa hat (Christmas), carnival mask, bunny ears (Easter), a flag (civic holidays), hard hat (Labor Day), balloon, flower, crown (Reyes), red lantern (Spring Festival, Mid-Autumn) and sunglasses (other days off).
