<h1 align="center">Tintinha</h1>

<p align="center">A tiny ink drop that wears headphones when you're in a meeting.</p>

<p align="center">
  <img src="docs/badge-photo.jpg" width="38%" alt="The printed badge on a wooden desk. Tintinha walks with a lantern on the e-paper display, above the word Free">
  <a href="https://raphaelbs.github.io/tintinha/"><img src="docs/badge-3d.gif" width="38%" alt="The 3D model of the badge turns once, then comes apart to show the board, speaker, battery and printed parts"></a>
</p>

<p align="center">
  <img src="docs/lembrete.png" width="30%" alt="Tintinha is free, with ten minutes to go before a 10 AM product review">
  <img src="docs/reuniao.png" width="30%" alt="Tintinha puts on headphones and shows the meeting end time">
  <img src="docs/cansada.png" width="30%" alt="Tintinha looks tired after three meetings in a row">
</p>

<p align="center">
  <a href="https://raphaelbs.github.io/tintinha/"><strong>Try Tintinha in your browser</strong></a> ·
  <a href="SETUP.md">Build your badge</a> ·
  <a href="#print-the-case">Print the case</a> ·
  <a href="https://github.com/raphaelbs/tintinha/releases/latest">Latest firmware</a>
</p>

Tintinha is a desk sign for Google Calendar. Put the 1.54-inch e-paper badge on your desk or by your door. People walking by can see when you'll be free, and you can hear a reminder before your next call. By the third meeting in a row, even the flower on Tintinha's desk starts to droop.

The badge downloads your schedule over Wi-Fi, then uses its own clock for reminders and meeting changes. The screen stays readable while the board sleeps. Once your calendar has synced, a Wi-Fi outage won't silence reminders for the meetings it already knows about.

## Get started

- **Just curious?** [Meet Tintinha](https://raphaelbs.github.io/tintinha/), spend a day with her or press her buttons. The [full simulator](https://raphaelbs.github.io/tintinha/simulator.html) goes further. It's 09:45 and a 15-minute call starts at 10:00. Choose **60×** and press **Play** to hear the reminders. Try **Plic** and **Ploc** with a tap, a click or the **B** (Plic) and **P** (Ploc) keys. The demo uses a fictional calendar and runs entirely in your browser.
- **Building your first badge?** The [setup guide](SETUP.md) walks you through the [Waveshare ESP32-S3-ePaper-1.54 V2](https://www.waveshare.com/esp32-s3-epaper-1.54.htm), the [Google Apps Script relay](relay/Code.gs) and Wi-Fi setup from your phone.
- **Already running v1.2.1 or later?** Open **Updates → Check now** from the main menu and choose **Install**. On v1.2.1 through v1.7.0, look under **Settings → Updates**. After the restart, press **Plic** and highlight **Info** to see the installed version.
- **Sharing your workspace?** Turn off **Settings → Screen & sound → Show titles** to hide meeting names on the status and confirmation screens.

## The next four hours

For a meeting at **20:30**, Tintinha simply says **Free** until **16:30**. Then the title, duration and timeline appear together. A tiny drop marks **now**, with the past hour to its left and four hours ahead. The timeline stays on screen during the call.

<p align="center">
  <img src="docs/timeline.gif" width="360" alt="At 16:30 an arrow appears on the right. The 20:30 call comes into view and moves toward the drop as afternoon turns to night.">
  <img src="docs/meetings.gif" width="360" alt="Two short calls at 10:00 and 10:30. Tintinha counts down, puts on headphones for each meeting and returns to Free at 10:45.">
</p>

Watch the evening call move toward the drop, then follow two **15-minute meetings** on a rainy morning. The solid block matches the title. Outlines mark other meetings and the dotted blocks show recent ones. Each small tick is 15 minutes. When the last meeting ends, **Free** returns. Tomorrow's schedule waits until midnight.

These are time lapses from the firmware simulator. On the badge, the timeline advances every five minutes, or every minute during a countdown. Its clock handles those changes without a Wi-Fi connection.

**When do you sleep?** Set **Settings → Sync → Inactive hours** to your usual bedtime and wake-up time. Tintinha naps and pauses background sync from **23:00 to 07:00** by default. Meetings and reminders already on the badge still work. [Adjust the schedule](SETUP.md#inactive-hours).

<p align="center">
  <img src="docs/sleep-sync.gif" width="300" alt="Tintinha dozes in her hammock with a calendar over her face during a sync, then without it again.">
</p>

Try the **Sleeping** scenario and tap **Ploc**. The calendar lands on her face like a book, under a crescent moon. The best she can manage is **…?** without waking up.

## Two buttons

**Plic** is the top button, a falling drop. It opens the menu and brings the next item down. **Ploc** is the bottom one, the drop landing in water. It selects, syncs and confirms. The printed buttons have the same symbols. The board labels them BOOT and PWR. Their jobs change with the screen, so a label like **Next** or **Open** appears beside each one when you click and leaves after one second. The simulator also names the current job beside each button.

| Button | On the status screen | In a menu |
| --- | --- | --- |
| Tap **Plic** | Open the menu | Next item |
| Hold **Plic** | Enter USB mode for up to 60 seconds. Tap either button to leave | Previous item |
| Tap **Ploc** | Sync and check for firmware while free, set up Wi-Fi while offline, or ask to finish the current meeting | Select |
| Hold **Ploc** | The same as a tap | Go back |

### A 10 AM meeting

Reminders are off by default. Open **Settings → Reminders → Count** and tap **Ploc** twice. The first two reminders are already set to **10 minutes** and **1 minute** before the meeting. You can set up to five, each from 1 to 60 minutes ahead.

| Time | What happens |
| --- | --- |
| 09:50 | The **Drops** chime plays. A bell and **10 min** appear in Tintinha's speech bubble. **Free until 10:00** stays beside her. |
| 09:51–09:58 | The countdown changes silently each minute, without turning on Wi-Fi. |
| 09:59 | The bubble reads **1 min** and the last reminder plays. |
| 10:00 | The **Call** chime plays. Tintinha puts on her headphones and shows when the meeting ends. |

To save battery, turn off **Settings → Reminders → Countdown**. You'll see the reminder number, such as **1/2**, alongside the start time. Use **Meetings** to choose which calendar events should change your status and trigger alerts.

**Finished early?** Tap **Ploc** to open [Meeting over?](docs/meeting-over.png). **OK** is selected, so a second tap of **Ploc** takes the headphones off. To cancel, tap **Plic** to highlight **Cancel**, then tap **Ploc**. Holding **Ploc** or waiting ten seconds also cancels.

This only ends the current occurrence on your badge. Your calendar, guests and future meetings stay unchanged. If another meeting is already in progress, Tintinha keeps her headphones on.

## Rabisco sings the alerts

<p align="center">
  <a href="https://raphaelbs.github.io/tintinha/"><img src="docs/rabisco.gif" width="560" alt="Rabisco, a round white bird with an ink outline, hops and sings beside the black badge on a desk. The display says In a meeting until 10:15"></a>
</p>

**Rabisco** is the little bird who follows Tintinha around. He sits on a branch in her backyard, naps beside her at night and hangs from the [pocket clip](docs/case/) of the printed case. His name means *scribble* in Portuguese.

He can also sing your alerts. Open **Settings → Ringtones**, choose **Reminders** or **Start**, then **Rabisco**. Pick **Chirp** for a few quick peeps or **Serenade** for the whole song. To hear him first, [spend a day with Tintinha](https://raphaelbs.github.io/tintinha/) in your browser.

## Rain in the morning, clear skies by lunch

<p align="center">
  <img src="docs/morning.png" width="30%" alt="On a rainy morning, Tintinha shelters her coffee under a leaf">
  <img src="docs/afternoon.png" width="30%" alt="A sunny afternoon at 28 degrees Celsius, with sunglasses and a flower">
  <img src="docs/night.png" width="30%" alt="Tintinha and Rabisco, the little bird, sleep in a hammock under the clouds">
</p>

Meet **Quintal**, the backyard where Tintinha and Rabisco spend the day. Turn on **Settings → Weather** and watch her shelter a cup of coffee under a leaf, play on a swing during a long break or tuck herself into a hammock at night.

Three times of day, nine kinds of weather and three moods make 81 scenes. If the forecast expires, the [illustrations](art/quintal) still follow the time of day. Meetings, holidays and battery warnings take priority.

Weather is off by default. When you enable it, [IPWhois](https://ipwhois.io/documentation) estimates the city from your public IP address. If it picks the wrong city, open [**Weather → Change city**](docs/weather-settings.png), scan the QR code, type the city on your phone and choose a match on the badge. Tintinha remembers your choice for each Wi-Fi network.

[Open-Meteo](https://open-meteo.com/en/docs) supplies hourly forecasts for the city's rounded coordinates. City search uses [GeoNames](https://www.geonames.org/) through [Open-Meteo Geocoding](https://open-meteo.com/en/docs/geocoding-api). The badge keeps your Wi-Fi name, password and calendar out of these requests. [How location, caching and attribution work](SETUP.md#weather-and-time-of-day).

**Can I help without writing code?** Tintinha asks once if she may send an anonymous daily report with crashes, failed syncs and battery use. Nothing is sent unless you press **Yes**. [See every field](SETUP.md#anonymous-reports).

## A drop with every tap

<p align="center">
  <img src="docs/gota-3d.gif" width="36%" alt="The carousel moves from Wi-Fi through Settings and Updates to Info, which shows the installed version">
  <img src="docs/animations.png" width="36%" alt="Animations selected in Screen and sound, with the battery in the upper right">
</p>

Tap **Plic** to open the **3D drop** carousel. The big hollow drop on the ground is your selection, and the next items wait above it. Tap again to bring one down, or hold to go back up. The battery stays in the upper right. Highlight **Info** to see the firmware version under its name.

Quick taps count separately, even if the drop is still moving. From **Meetings**, three **Plic** taps reach **Updates**, four reach **Info**, five reach **Battery** and six reach **Exit**.

**Is there a new version?** A short **Ploc** press while free checks [GitHub Releases](https://github.com/raphaelbs/tintinha/releases/latest) on the same connection as a successful calendar sync. If a new version is ready, Tintinha says **I got news!** and lists what changed since your version, in your language. Tap **Ploc** again to install, or **Plic** then **Ploc** for **Not now**. Holding **Ploc** or waiting half a minute also skips it. During the download, a drop fills up beside her. This works with automatic updates turned off. [When updates wait](SETUP.md#updates-over-wi-fi).

Turn on **Settings → Screen & sound → Animations** to see the drop land and splash. Fast refresh is [experimental](SETUP.md#menu-effects), so new badges start with animations off. Updates keep your motion preference.

<details>
<summary><strong>Sync feedback and battery display</strong></summary>

<p align="center">
  <img src="docs/sincronizar.gif" width="30%" alt="After a tap of Ploc, Tintinha looks at a calendar and a drop turns into sync arrows">
  <img src="docs/sincronizar-lembrete.gif" width="30%" alt="Let me look! temporarily replaces the countdown in Tintinha's speech bubble while she checks her calendar">
  <img src="docs/bateria.gif" width="30%" alt="The battery setting cycles through Both, Percentage and Icon">
</p>

Tap **Ploc** while free. Tintinha says **Let me look!** and picks up her calendar, and a drop turns into arrows before Wi-Fi connects. The bubble shows one message at a time. When the sync ends, she goes back to what she was doing. If a reminder is active, the countdown returns too.

Under **Settings → Screen & sound → Battery**, choose **Both**, **Percentage** or **Icon**. The readout changes immediately.

</details>

<details>
<summary><strong>Pick a sound for each alert</strong></summary>

Open **Settings → Ringtones**, choose **Reminders** or **Start**, then pick who plays it. Any sound works for either alert. Browse the [sound list](docs/pulso.png) silently with **Plic**. Tap **Ploc** to select and preview a sound. Either button stops playback.

| Group | Sound | What you'll hear |
| --- | --- | --- |
| Tintinha | Drops | Three rising notes, twice. The default for reminders, about 2.3 seconds. |
| | Plink | A single note. |
| | Plic-ploc | Two falling notes. |
| Rabisco | Chirp | Two falling peeps, three times. |
| | Hello | Two falling peeps and a rising one, three times. |
| | Birdsong | Whistles, a trill and a falling peep, twice. |
| | Serenade | A longer song, about 4.7 seconds. |
| Classics | Call | Two falling notes, three times. The default for a meeting start, about 3.5 seconds. |
| | Pulse | Four groups of two short notes and a long note, about 5.4 seconds in all. |

**Silent** changes the screen without sound for that alert.

</details>

<details>
<summary><strong>Why is she hungry? And where did the confetti come from?</strong></summary>

<p align="center">
  <img src="docs/fome.png" width="30%" alt="At ten percent battery, Tintinha asks for a charge">
  <img src="docs/sexta.png" width="30%" alt="Tintinha throws confetti on Friday afternoon">
  <img src="docs/natal.png" width="30%" alt="Tintinha wearing a Santa hat on Christmas Day">
</p>

Below 20% battery she gets hungry. On Fridays after 4 PM she celebrates. On holidays she dresses for the occasion, based on the selected language. During inactive hours she takes a nap. [Meet all her moods](SETUP.md#tintinha).

</details>

## Print the case

<p align="center">
  <a href="docs/case/"><img src="docs/case/images/photo-back.jpg" width="38%" alt="Back of the printed case, with Rabisco, the little bird, on the pocket clip, the GPIO header flush with the cover and two orange buttons on the side"></a>
  <a href="docs/case/#move-the-board-and-speaker"><img src="docs/case/images/photo-inside.jpg" width="38%" alt="The open case with the Waveshare board, speaker and brass standoffs in place and the battery beside it"></a>
</p>

The black drop in the [simulator](https://raphaelbs.github.io/tintinha/simulator.html) is **Gotinha Direta**, a printable replacement for the white case on the non-touch Waveshare V2. **You reuse everything that came inside the white case**, down to the screws: board and display, speaker, battery, insulating sheet, standoffs and fasteners.

[**See it in 3D**](https://raphaelbs.github.io/tintinha/simulator.html#3d) and turn the case, open the back, take it apart or watch the same parts move from the white case to the drop. The display keeps running the firmware.

The [MakerWorld page](https://makerworld.com/en/models/3900538-gotinha-case-for-waveshare-esp32-s3-epaper-1-54#profileId-4525606) has a 3MF file that is ready to print. To print from this repository, start with the [small fit tests](docs/case/fit-test/), then print [gotinha.3mf](docs/case/gotinha.3mf) or the [STL files](docs/case/stl/) and follow the [assembly guide](docs/case/). It also covers two [backs without a clip](docs/case/optional/). The battery has to sit between the GPIO header and the buttons, so [check yours](docs/case/README.md#check-your-battery) first. This revision has been printed and assembled, as in the photos.

[Guia de montagem em português](docs/case/README.pt-BR.md) · [Capinha no MakerWorld](https://makerworld.com/pt/models/3900538-gotinha-case-for-waveshare-esp32-s3-epaper-1-54#profileId-4525606)

## Before a release

The [browser simulator](https://raphaelbs.github.io/tintinha/simulator.html) runs the badge's C++ through WebAssembly. Edit calls in **Agenda** or change weather, power and connectivity in **Device**. In **Frames**, step through an animation. Switch between **Ideal** for the original drawing and **E-paper** for an estimate of ink settling and ghosting. The browser uses simulated Wi-Fi, city searches and updates. [How it works and how to build it](web/README.md).

The [native simulator](test/simulate.sh) produced the screen captures and time lapses on this page. [Run it locally](SETUP.md#testing-before-a-push) and open `motion.html` to compare the drawing and both display masks through the final hold. The [release workflow](.github/workflows/release.yml) builds and tests the ESP32 firmware before publishing an [over-the-air update](SETUP.md#updates-over-wi-fi). The [Simulator workflow](.github/workflows/pages.yml) checks the browser's pixels and audio against the native run before updating GitHub Pages.

[AGENTS.md](AGENTS.md) holds the rules for coding agents, starting with how the two buttons work and what the screen says about them. Two skills go deeper. Use [`$tintinha-animations`](.agents/skills/tintinha-animations/SKILL.md) to design a transition or trace residual ink on the display. Use [`$tintinha-ota`](.agents/skills/tintinha-ota/SKILL.md) to simulate an upgrade from an older badge and verify the published firmware.

## License

Tintinha is free software under the [GNU General Public License v3.0](LICENSE.md). You can use, change and share it. If you distribute a modified firmware, publish its source under the same license.

The firmware includes [GxEPD2](https://github.com/ZinggJM/GxEPD2), which is also GPL-3.0. Other third-party code, fonts and data keep their own licenses, listed in the [credits](SETUP.md#credits) and beside the files they cover.
