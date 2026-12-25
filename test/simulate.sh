#!/usr/bin/env bash
# Run after pio run. Pass a directory for PBMs, tones and a slow-motion replay.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
source test/sim/prepare.sh

g++ -std=c++17 -Iinclude src/reminders.cpp test/reminders.cpp -o "$tmp/reminders"
"$tmp/reminders"
panel=lib/epaper154
g++ -std=gnu++17 -O1 -DARDUINO=108 -I$panel/example -I$panel/src -I$panel/sim -I"$gfx" \
  "$gfx/Adafruit_GFX.cpp" $panel/example/ball.cpp -o "$tmp/ball"
"$tmp/ball"
gcc -O1 -fdata-sections -c "$fonts/u8g2_fonts.c" -o "$tmp/fonts.o"
gcc -c lib/qrcodegen/qrcodegen.c -o "$tmp/qr.o"
g++ -std=gnu++17 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -DARDUINO=108 '-DTELEMETRY_KEY="phc_simulated"' \
  -Itest/sim -I"$tmp" -Iinclude -Ilib/qrcodegen -Ilib/epaper154/src -Ilib/epaper154/sim -I"$gfx" -I"$fonts" -I"$deps/ArduinoJson/src" \
  "$gfx/Adafruit_GFX.cpp" "$fonts/U8g2_for_Adafruit_GFX.cpp" "$tmp/fonts.o" "$tmp/qr.o" \
  src/{main,menu,ui,reminders,i18n,holidays,audio,ota,weather,portal,telemetry}.cpp test/sim/scenarios.cpp -o "$tmp/simulate"
if [[ $# -eq 0 ]]; then
  timeout 60 "$tmp/simulate"
else
  mkdir -p "$1"
  # A failing scan is the most useful one to see. Keep the exit status
  # even if we successfully build a replay of the offending transition.
  status=0
  timeout 60 "$tmp/simulate" "$1" "${2:-pt}" "$tmp/scans" || status=$?
  if [[ -s "$tmp/scans" ]]; then
    python3 lib/epaper154/sim/replay.py "$tmp/scans" "$1/motion.html" "${2:-pt}"
  fi
  exit "$status"
fi
