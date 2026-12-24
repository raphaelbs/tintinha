#pragma once
#include <stdint.h>
// ---- Fixed behaviour (user-facing options live in the on-device menu) ----
constexpr int FETCH_HOURS = 168;         // one week ahead
constexpr uint32_t AGENDA_AHEAD_S = 4 * 3600;
constexpr uint32_t AGENDA_HISTORY_S = 3600;
constexpr uint32_t AGENDA_TICK_S = 5 * 60;  // display only, while the timeline is visible
constexpr int STALE_AFTER_MIN = 120;     // show an "offline" note after this long without a sync
constexpr int RETRY_BASE_S = 120;        // failed sync: retry after 2, 4, 8... min
constexpr int RETRY_MAX_S = 3600;
constexpr float LOW_BATT_V = 3.45f;      // small warning on screen
constexpr float CRITICAL_BATT_V = 3.30f; // "charge me" screen, stop syncing
constexpr int MAINTENANCE_S = 60;        // hold Plic (BOOT) on wake: stay awake for flashing
constexpr int MENU_TIMEOUT_S = 45;       // menu closes after this long without a key
constexpr uint32_t KEYS_MS = 1000;       // button icons leave the menu after this long without a key
constexpr int CONFIRM_S = 10;            // fixed window for confirmations
constexpr int LONG_PRESS_MS = 600;

// ---- Board pins: Waveshare ESP32-S3-ePaper-1.54 V2 ----
constexpr int PIN_EPD_MOSI = 13, PIN_EPD_SCK = 12, PIN_EPD_CS = 11;
constexpr int PIN_EPD_DC = 10, PIN_EPD_RST = 9, PIN_EPD_BUSY = 8;
constexpr int PIN_EPD_PWR = 6;     // LOW = panel powered
constexpr int PIN_AUDIO_PWR = 42;  // LOW = audio rail on
constexpr int PIN_PA_EN = 46;      // speaker amplifier, HIGH = on
constexpr int PIN_I2S_MCLK = 14, PIN_I2S_BCLK = 15, PIN_I2S_WS = 38, PIN_I2S_DOUT = 45;
constexpr int PIN_VBAT_HOLD = 17;  // HIGH = stay on when running from battery
constexpr int PIN_BTN_BOOT = 0, PIN_BTN_PWR = 18; // active LOW
constexpr int PIN_PLIC = PIN_BTN_BOOT;  // the upper button opens the menu and moves through it
constexpr int PIN_PLOC = PIN_BTN_PWR;   // the lower one syncs, selects and confirms
constexpr int PIN_RTC_INT = 5;     // PCF85063 alarm, active LOW
constexpr int PIN_BAT_ADC = 4;     // Vbat / 2
constexpr int PIN_LED = 3;         // green LED, LOW = on (lit while awake)
constexpr int PIN_I2C_SDA = 47, PIN_I2C_SCL = 48;
