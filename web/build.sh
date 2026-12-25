#!/usr/bin/env bash
# Build a self-contained static site. All paths in the site are relative.
set -euo pipefail
cd "$(dirname "$0")/.."
out=${1:-.pio/pages}
mkdir -p "$out"
out=$(realpath "$out")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
source test/sim/prepare.sh
version=${FW_VERSION:-$(git describe --tags --abbrev=0 --match 'v[0-9]*' | sed 's/^v//')}
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+([+-][.0-9A-Za-z-]+)?$ ]]
printf '#define FW_VERSION "%s"\n' "$version" >"$tmp/fw_version.h"

# The newest entry of each news file, as the news of the fictional v9.9.9.
for code in en pt es fr de zh; do
  echo "\"9.9.9\\n\""
  awk 'NR > 1 { if ($0 ~ /^[0-9]+\.[0-9]+\.[0-9]+$/) exit; gsub(/["\\]/, "\\\\&"); printf "\"%s\\n\"\n", $0 }' "news/news-$code.txt"
  echo ","
done >"$tmp/news.inc"

# keys.cpp stands between the firmware and these drawing calls.
wrap=()
for symbol in $(sed -n 's/^WRAP[_BOL]*("\([^"]*\)".*/\1/p' web/keys.cpp); do
  wrap+=("-Wl,--wrap=$symbol")
done

emcc -O2 -fdata-sections -c "$fonts/u8g2_fonts.c" -o "$tmp/fonts.o"
emcc -Os -c lib/qrcodegen/qrcodegen.c -o "$tmp/qr.o"
em++ -std=gnu++17 -O2 -fexceptions -DARDUINO=108 '-DTELEMETRY_KEY="phc_simulated"' -ffunction-sections -fdata-sections \
  -Itest/sim -I"$tmp" -Iinclude -Ilib/qrcodegen -Ilib/epaper154/src -Ilib/epaper154/sim -I"$gfx" -I"$fonts" -I"$deps/ArduinoJson/src" \
  "$gfx/Adafruit_GFX.cpp" "$fonts/U8g2_for_Adafruit_GFX.cpp" "$tmp/fonts.o" "$tmp/qr.o" \
  src/{main,menu,ui,reminders,i18n,holidays,audio,ota,weather,portal,telemetry}.cpp web/{bridge,keys}.cpp "${wrap[@]}" \
  --no-entry -sENVIRONMENT=worker -sMODULARIZE -sEXPORT_ES6 -sALLOW_MEMORY_GROWTH \
  -sSTACK_SIZE=524288 -sASYNCIFY -sASYNCIFY_STACK_SIZE=131072 -sEXPORTED_RUNTIME_METHODS=ccall \
  -o "$out/firmware.mjs"
cp -r web/site/. lib/epaper154/sim/ink.js "$out/"
echo "Tintinha v$version ready in $out"
