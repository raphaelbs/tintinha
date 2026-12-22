# Prepare the hardware stubs for the native and WebAssembly simulations.
# Source from the repository root, with an empty temporary directory $tmp.
deps="${PLATFORMIO_LIBDEPS_DIR:-.pio/libdeps}/epaper154"
gfx="$deps/Adafruit GFX Library/src"
fonts="$deps/U8g2_for_Adafruit_GFX/src"
if [[ ! -f "$fonts/u8g2_fonts.c" ]]; then
  echo "Run pio run with PLATFORMIO_LIBDEPS_DIR set first. See SETUP.md." >&2
  exit 1
fi

python3 tools/quintal.py "$tmp/quintal_data.h"
mkdir "$tmp/driver"
# Keep test headers off the ESP32's include path.
for header in Wire SPI Print Preferences ESP_I2S WiFi WiFiClientSecure HTTPClient \
              Adafruit_I2CDevice Adafruit_SPIDevice driver/gpio driver/rtc_io esp_sleep esp_system esp_random; do
  echo '#include "hardware.h"' > "$tmp/$header.h"
done
for header in esp_https_ota esp_crt_bundle esp_ota_ops esp_http_client; do
  echo '#include "ota.h"' > "$tmp/$header.h"
done
for header in WebServer DNSServer; do
  echo '#include "portal.h"' > "$tmp/$header.h"
done
