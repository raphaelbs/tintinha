#!/usr/bin/env bash
# Run after pio run. Pass a directory for PBMs, tones and a slow-motion replay.
set -euo pipefail
cd "$(dirname "$0")/.."
deps="${PLATFORMIO_LIBDEPS_DIR:-.pio/libdeps}/epaper154"
gfx="$deps/Adafruit GFX Library/src"
fonts="$deps/U8g2_for_Adafruit_GFX/src"
if [[ ! -f "$fonts/u8g2_fonts.c" ]]; then
  echo "Run pio run with PLATFORMIO_LIBDEPS_DIR set first. See SETUP.md." >&2
  exit 1
fi

tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
python3 tools/quintal.py "$tmp/quintal_data.h"
mkdir "$tmp/driver"
# Keep test headers off the ESP32's include path.
for header in Wire SPI Print Preferences ESP_I2S WiFi WiFiClientSecure HTTPClient \
              Adafruit_I2CDevice Adafruit_SPIDevice driver/gpio driver/rtc_io esp_sleep; do
  echo '#include "hardware.h"' > "$tmp/$header.h"
done
for header in esp_https_ota esp_crt_bundle esp_ota_ops esp_http_client; do
  echo '#include "ota.h"' > "$tmp/$header.h"
done
for header in WebServer DNSServer; do
  echo '#include "portal.h"' > "$tmp/$header.h"
done

g++ -std=c++17 -Iinclude src/reminders.cpp test/reminders.cpp -o "$tmp/reminders"
"$tmp/reminders"
gcc -O1 -fdata-sections -c "$fonts/u8g2_fonts.c" -o "$tmp/fonts.o"
gcc -c lib/qrcodegen/qrcodegen.c -o "$tmp/qr.o"
g++ -std=gnu++17 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -DARDUINO=108 \
  -Itest/sim -I"$tmp" -Iinclude -Ilib/qrcodegen -I"$gfx" -I"$fonts" -I"$deps/ArduinoJson/src" \
  "$gfx/Adafruit_GFX.cpp" "$fonts/U8g2_for_Adafruit_GFX.cpp" "$tmp/fonts.o" "$tmp/qr.o" \
  src/{main,menu,ui,reminders,i18n,holidays,audio,ota,weather,portal}.cpp test/sim/scenarios.cpp -o "$tmp/simulate"
if [[ $# -eq 0 ]]; then
  timeout 30 "$tmp/simulate"
else
  mkdir -p "$1"
  # A failing scan is the most useful one to see. Keep the exit status
  # even if we successfully build a replay of the offending transition.
  status=0
  timeout 30 "$tmp/simulate" "$1" "${2:-pt}" "$tmp/scans" || status=$?
  if [[ -s "$tmp/scans" ]]; then
    python3 test/sim/replay.py "$tmp/scans" "$1/motion.html" "${2:-pt}"
  fi
  exit "$status"
fi
