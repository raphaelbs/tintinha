<h1 align="center">Tintinha</h1>

<p align="center">A tiny ink drop that wears headphones when you're in a meeting.</p>

<p align="center">
  <img src="docs/lembrete.png" width="30%" alt="Tintinha is free, with ten minutes to go before a 10 AM product review">
  <img src="docs/reuniao.png" width="30%" alt="Tintinha puts on headphones and shows the meeting end time">
  <img src="docs/cansada.png" width="30%" alt="Tintinha looks tired after three meetings in a row">
</p>

<p align="center">
  <a href="SETUP.md">Build your badge</a> ·
  <a href="https://github.com/raphaelbs/tintinha/releases/latest">Latest firmware</a> ·
  <a href="SETUP.md#testing-before-a-push">Run the simulator</a>
</p>

Tintinha is a desk sign for Google Calendar. Put the 1.54-inch e-paper badge on your desk or by your door. People walking by can see when you'll be free, and you can hear a reminder before your next call. By the third meeting in a row, even the ink drop needs a break.

The badge downloads your schedule over Wi-Fi, then uses its own clock for reminders and meeting changes. The screen stays readable while the board sleeps. Once your calendar has synced, a Wi-Fi outage won't silence reminders for the meetings it already knows about.

## Get started

- **Building your first badge?** The [setup guide](SETUP.md) walks you through the [Waveshare ESP32-S3-ePaper-1.54 V2](https://www.waveshare.com/esp32-s3-epaper-1.54.htm), the [Google Apps Script relay](relay/Code.gs) and Wi-Fi setup from your phone.
- **Already running v1.2.1 or later?** Open **Settings → Updates → Check now** and choose **Install**. After the restart, tap **PWR** to see the version in the lower-right corner of the menu. **Settings → Updates → Version** shows it in larger type.
- **Want the ink drop?** Choose **Settings → Screen & sound → Theme → Tintinha**. Choose **Classic** for a text schedule or **Door sign** for large **COME IN** and **BUSY** messages. Turn off **Show titles** to keep meeting names private.

## Two buttons

| Button | On the status screen | In a menu |
| --- | --- | --- |
| Tap **PWR** | Open the menu | Move down |
| Hold **PWR** | Open the menu | Move up |
| Tap **BOOT** | Sync while free, or ask to finish the current meeting | Select |
| Hold **BOOT** | Enter USB mode for 60 seconds | Go back |

### A 10 AM meeting

Reminders are off by default. Open **Settings → Reminders → Count** and tap **BOOT** twice. The first two reminders are already set to **10 minutes** and **1 minute** before the meeting. You can set up to five, each from 1 to 60 minutes ahead.

| Time | What happens |
| --- | --- |
| 09:50 | The **Drops** chime plays. A bell, **10 min** and **10:00** take the place of the signal and sleep icons. |
| 09:51–09:58 | The countdown changes silently each minute, without turning on Wi-Fi. |
| 09:59 | The bell fills in and the last reminder plays. |
| 10:00 | The **Call** chime plays. Tintinha puts on her headphones and shows when the meeting ends. |

To save battery, turn off **Settings → Reminders → Countdown**. You'll see the reminder number, such as **1/2**, alongside the start time. Use **Meetings** to choose which calendar events should change your status and trigger alerts.

**Finished early?** Tap **BOOT** to open [Meeting over?](docs/meeting-over.png). **OK** is selected, so a second tap of **BOOT** takes the headphones off. To cancel, tap **PWR** to highlight **Cancel**, then tap **BOOT**. Holding **BOOT** or waiting ten seconds also cancels.

This only ends the current occurrence on your badge. Your calendar, guests and future meetings stay unchanged. If another meeting is already in progress, Tintinha keeps her headphones on.

## Rain in the morning, clear skies by lunch

<p align="center">
  <img src="docs/morning.png" width="30%" alt="A rainy morning at 18 degrees Celsius, with a mug and umbrella">
  <img src="docs/afternoon.png" width="30%" alt="A sunny afternoon at 28 degrees Celsius, with sunglasses and a flower">
  <img src="docs/night.png" width="30%" alt="A cloudy night at 15 degrees Celsius, with a crescent moon and a lantern">
</p>

Turn on **Settings → Weather** to give Tintinha 27 scenes. Morning, afternoon and night each have a drawing for clear skies, a few clouds, overcast skies, fog, drizzle, rain, thunderstorms, snow and wind. She carries coffee in the morning, a flower in the afternoon and a lantern at night. Meetings, holidays and battery warnings still get their own expressions.

Weather is off by default. When you enable it, [IPWhois](https://ipwhois.io/documentation) estimates the city from your public IP address. If it picks the wrong city, open [**Weather → Change city**](docs/weather-settings.png), scan the QR code, type the city on your phone and choose a match on the badge. Tintinha remembers your choice for each Wi-Fi network.

[Open-Meteo](https://open-meteo.com/en/docs) supplies hourly forecasts for the city's rounded coordinates. City search uses [GeoNames](https://www.geonames.org/) through [Open-Meteo Geocoding](https://open-meteo.com/en/docs/geocoding-api). The badge keeps your Wi-Fi name, password and calendar out of these requests. [How location, caching and attribution work](SETUP.md#weather-and-time-of-day).

## A drop with every tap

<p align="center">
  <img src="docs/gota-3d.gif" width="30%" alt="The Settings icon tilts forward, drops and splashes in the vertical carousel">
  <img src="docs/gota.gif" width="30%" alt="The selected menu icon drops into the center and splashes">
  <img src="docs/giro-3d.gif" width="30%" alt="The Settings carousel turns sideways to bring Ringtones to the front">
</p>

Under **Settings → Screen & sound → Menu effect**, tap **BOOT** to cycle through **None**, **3D drop**, **Ink drop** and **3D spin**. Hold **BOOT** to return and try it with **PWR**. In **3D drop**, a tap brings the next icon down from above. Hold **PWR** to move back up.

Fast animation is [experimental](SETUP.md#menu-effects). The badge briefly clears the drop's column when you exit the vertical carousel. If an outline lingers, select **None**, the default. The simulator shows the intended frames, and a physical panel may look different.

<details>
<summary><strong>Sync feedback and battery display</strong></summary>

<p align="center">
  <img src="docs/sincronizar.gif" width="30%" alt="A drop turns into sync arrows after a tap of BOOT">
  <img src="docs/sincronizar-lembrete.gif" width="30%" alt="The sync arrows replace the bell while the countdown stays visible">
  <img src="docs/bateria.gif" width="30%" alt="The battery setting cycles through Both, Percentage and Icon">
</p>

Tap **BOOT** while free. A drop turns into arrows before Wi-Fi connects. During a reminder, only the bell changes, leaving the countdown and meeting time visible.

Under **Settings → Screen & sound → Battery**, choose **Both**, **Percentage** or **Icon**. The top bar changes immediately.

</details>

<details>
<summary><strong>Pick a sound for each alert</strong></summary>

Open **Settings → Ringtones** and choose **Reminders** or **Start**. Browse the [sound list](docs/pulso.png) silently with **PWR**. Tap **BOOT** to select and preview a sound. Either button stops playback.

| Sound | What you'll hear |
| --- | --- |
| Drops | Three rising notes, twice. The default reminder lasts about 2.3 seconds. |
| Call | Three falling notes, three times. The default start alert lasts about 3.5 seconds. |
| Pulse | Four groups of three short notes and a long note, about 5.4 seconds in all. |
| Short | One note for a reminder or two for a meeting start. |
| Silent | The screen changes without sound for that alert. |

</details>

<details>
<summary><strong>Why is she hungry? And where did the confetti come from?</strong></summary>

<p align="center">
  <img src="docs/fome.png" width="30%" alt="At ten percent battery, Tintinha asks for a charge">
  <img src="docs/sexta.png" width="30%" alt="Tintinha throws confetti on Friday afternoon">
  <img src="docs/natal.png" width="30%" alt="Tintinha wearing a Santa hat on Christmas Day">
</p>

Below 20% battery she gets hungry. On Fridays after 4 PM she celebrates. On holidays she dresses for the occasion, based on the selected language. Outside working hours she takes a nap. [Meet all her moods](SETUP.md#tintinha).

</details>

## Before a release

The [simulator](test/simulate.sh) runs the firmware with a fictional calendar, simulated buttons and a 200 × 200 display. It produced every screen on this page. The [release workflow](.github/workflows/release.yml) builds the ESP32 firmware and runs the tests before publishing an [over-the-air update](SETUP.md#updates-over-wi-fi).

Two Codex skills live in this repository. Use [`$tintinha-animations`](.agents/skills/tintinha-animations/SKILL.md) to design a transition or trace residual ink on the display. Use [`$tintinha-ota`](.agents/skills/tintinha-ota/SKILL.md) to simulate an upgrade from an older badge and verify the published firmware.
