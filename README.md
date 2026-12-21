# Meeting Badge

A low-power e-paper badge that shows your Google Calendar status: **Free**, or **In a meeting** while one you chose is happening. It runs on the [Waveshare ESP32-S3-ePaper-1.54 V2](https://www.waveshare.com/esp32-s3-epaper-1.54.htm) and spends almost all its time in deep sleep, waking by the board's RTC alarm right when a meeting starts or ends.

- Google Calendar through a small Apps Script relay (personal and work calendars merged)
- Up to 6 saved Wi-Fi networks, added from your phone by scanning a QR code
- On-device menu: pick which meetings switch the badge, sync settings, Wi-Fi, info
- Up to five reminders before each selected meeting, with a separate chime at the start
- Finish a meeting early on the badge with two taps of BOOT, leaving Google Calendar untouched
- Flash-free screen updates (only changed pixels are driven)
- Battery icon, charge estimate and measured battery life

See **[SETUP.md](SETUP.md)** for setup, usage and credits.
