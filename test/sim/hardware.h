#pragma once
#include "Arduino.h"
#include <ctime>

// ESP32 sleep and wake-up sources. No wall-clock waits.
using gpio_num_t = int;
constexpr int ESP_SLEEP_WAKEUP_TIMER = 1, ESP_SLEEP_WAKEUP_EXT1 = 2, ESP_SLEEP_WAKEUP_GPIO = 3;
constexpr int GPIO_INTR_LOW_LEVEL = 0, RTC_GPIO_MODE_INPUT_ONLY = 1, ESP_EXT1_WAKEUP_ANY_LOW = 1;
constexpr int ESP_PD_DOMAIN_RTC_PERIPH = 1, ESP_PD_OPTION_ON = 1;
inline int esp_sleep_get_wakeup_cause() { return sim::board.wake ? ESP_SLEEP_WAKEUP_EXT1 : 0; }
inline uint64_t esp_sleep_get_ext1_wakeup_status() { return sim::board.wake; }
inline void esp_sleep_enable_timer_wakeup(uint64_t us) { sim::board.timer = us / 1000; }
inline void esp_sleep_enable_ext1_wakeup(uint64_t mask, int) { sim::board.wakeSources = mask; }
inline void esp_light_sleep_start() {
  assert(!sim::board.wifiActive);
#ifdef __EMSCRIPTEN__
  sim::web::wait(sim::board.timer, true);
#else
  uint32_t wait = sim::board.timer;
  for (auto p : sim::board.presses)
    if (p.at > millis()) wait = min(wait, p.at - millis());
  delay(wait);
#endif
}
[[noreturn]] inline void esp_deep_sleep_start() { throw sim::Sleep{}; }
inline void esp_sleep_pd_config(int, int) {}
inline void esp_sleep_enable_gpio_wakeup() {}
inline void esp_sleep_disable_wakeup_source(int) {}
inline void gpio_hold_dis(int) {}
inline void gpio_hold_en(int) {}
inline void gpio_deep_sleep_hold_en() {}
inline void rtc_gpio_init(int) {}
inline void rtc_gpio_deinit(int) {}
inline void rtc_gpio_set_direction(int, int) {}
inline void rtc_gpio_pullup_en(int) {}
inline void rtc_gpio_pulldown_dis(int) {}
inline void gpio_wakeup_enable(int, int) {}
inline void gpio_wakeup_disable(int) {}

enum esp_reset_reason_t { ESP_RST_UNKNOWN, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_SW, ESP_RST_PANIC,
                          ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_DEEPSLEEP, ESP_RST_BROWNOUT };
inline esp_reset_reason_t esp_reset_reason() { return (esp_reset_reason_t)sim::board.resetReason; }
inline void esp_fill_random(void *p, size_t n) {
  static uint32_t seed = 1;
  for (auto b = static_cast<uint8_t *>(p); n--;) *b++ = (seed = seed * 1103515245 + 12345) >> 16;
}

// Keep the real RTC driver's BCD conversions and alarm writes in the test.
inline struct Bus {
  uint8_t address, reg, data[256]{};
  bool first;
  void begin(int, int) {}
  void beginTransmission(uint8_t a) { address = a; first = true; }
  int endTransmission(bool = true) { return 0; }
  void write(uint8_t b) {
    if (first) reg = b;
    else if (address == 0x51) data[reg++] = b;
    first = false;
  }
  void write(const uint8_t *p, size_t n) { while (n--) write(*p++); }
  int requestFrom(int, int n) {
    const time_t epoch = sim::board.now();
    const auto &t = *gmtime(&epoch);
    int i = 4;
    for (int v : {t.tm_sec, t.tm_min, t.tm_hour, t.tm_mday, t.tm_wday, t.tm_mon + 1, t.tm_year - 100})
      data[i++] = (v / 10) * 16 + v % 10;
    return n;
  }
  uint8_t read() { return data[reg++]; }
} Wire;

struct Preferences {
  bool begin(const char *, bool) { return true; }
  void end() {}
  bool isKey(const char *key) { return sim::board.flash.count(key); }
  size_t getBytesLength(const char *key) { return isKey(key) ? sim::board.flash.at(key).size() : 0; }
  size_t getBytes(const char *key, void *p, size_t capacity) {
    const size_t n = getBytesLength(key);
    if (!n || n > capacity) return 0;
    memcpy(p, sim::board.flash.at(key).data(), n);
    return n;
  }
  size_t putBytes(const char *key, const void *p, size_t n) {
    auto b = static_cast<const uint8_t *>(p);
    sim::board.flash[key].assign(b, b + n);
    return n;
  }
  float getFloat(const char *key, float fallback) {
    float f;
    return getBytes(key, &f, sizeof f) == sizeof f ? f : fallback;
  }
  void putFloat(const char *key, float f) { putBytes(key, &f, sizeof f); }
  void putString(const char *key, const String &s) { putBytes(key, s.c_str(), s.size() + 1); }
  String getString(const char *key, const char *fallback) {
    return isKey(key) ? (const char *)sim::board.flash.at(key).data() : fallback;
  }
  void remove(const char *key) { sim::board.flash.erase(key); }
};

// Count actual non-silent PCM output from audio.cpp, in frames per playback.
constexpr int I2S_MODE_STD = 0, I2S_DATA_BIT_WIDTH_16BIT = 16, I2S_SLOT_MODE_STEREO = 2;
struct I2SClass {
  int frames = 0;
  bool audible = false;
  void setPins(int, int, int, int, int) {}
  bool begin(int, int, int, int) { sim::board.samples.clear(); return true; }
  void write(uint8_t *buf, size_t n) {
#ifdef __EMSCRIPTEN__
    sim::web::audio(buf, n);
#endif
    if (!frames) sim::board.toneTimes.push_back(sim::board.now());
    const int elapsed = frames / 32;
    for (size_t i = 0; i < n; i += 4) {
      assert(buf[i] == buf[i + 2] && buf[i + 1] == buf[i + 3]);
      sim::board.samples.push_back((int16_t)(buf[i] | (buf[i + 1] << 8)));
    }
    frames += n / 4;
    audible |= std::any_of(buf, buf + n, [](uint8_t b) { return b != 0; });
    delay(frames / 32 - elapsed);  // advance the clock during a button-interruptible preview
  }
  void end() {
    if (!frames) return;
    assert(audible);
    sim::board.tones.push_back(frames);
  }
};

// No real network requests. The production parser reads the simulated relay response.
struct IPAddress {
  IPAddress() = default;
  int part[4]{};
  IPAddress(int a, int b, int c, int d) : part{a, b, c, d} {}
  String toString() const {
    return std::to_string(part[0]) + "." + std::to_string(part[1]) + "." + std::to_string(part[2]) + "." + std::to_string(part[3]);
  }
  bool operator==(const IPAddress &) const { return false; }
};
constexpr int WIFI_STA = 1, WIFI_AP = 2, WL_CONNECTED = 3, WL_NO_SSID_AVAIL = 4, WIFI_AUTH_OPEN = 0, WIFI_AUTH_WPA2_PSK = 3;
inline struct Radio {
  void persistent(bool) {}
  void mode(int) {}
  int scanNetworks(bool, bool, bool, int) { return sim::board.nearby.size(); }
  void scanDelete() {}
  int RSSI(int i) { return -40 - i; }
  String SSID(int i) { return sim::board.nearby.at(i); }
  int channel(int) { return 6; }
  int encryptionType(int i) {
    const auto &name = sim::board.nearby.at(i);
    return name == "Cafe" || name == "Guest garden" ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
  }
  uint8_t *BSSID(int i) {
    static uint8_t address[6];
    memset(address, 0x10 + i, 6);
    return address;
  }
  void macAddress(uint8_t *mac) { memset(mac, 0xab, 6); }
  void softAP(const char *name, const char *password) {
    assert(!strcmp(name, "Badge-ABAB") && strlen(password) == 8);
    sim::board.hotspot = true;
    sim::board.hotspotAt = sim::board.ms;
  }
  void softAPConfig(IPAddress, IPAddress, IPAddress, IPAddress, IPAddress) { assert(!sim::board.hotspot); }
  struct { void enableDhcpCaptivePortal() { assert(sim::board.hotspot); } } AP;
  int softAPgetStationNum() {
    const auto &b = sim::board;
    const uint32_t t = b.ms - b.hotspotAt;
    return b.phoneJoins && t >= b.phoneJoins && (!b.phoneLeaves || t < b.phoneLeaves);
  }
  void softAPdisconnect(bool) { sim::board.hotspot = false; }
  IPAddress softAPIP() { return {}; }
  void begin(const char *, const char *) {}
  int status() { return WL_CONNECTED; }
  bool hostByName(const char *, IPAddress &) { return true; }
  IPAddress dnsIP() { return {}; }
  void setDNS(IPAddress, IPAddress) {}
} WiFi;
struct WiFiClientSecure {
  void setCACert(const char *) {}
  void lastError(char *, int) {}
};
constexpr int HTTPC_STRICT_FOLLOW_REDIRECTS = 1, HTTP_CODE_OK = 200;
struct HTTPClient {
  void setFollowRedirects(int) {}
  void setTimeout(int) {}
  bool begin(WiFiClientSecure &, const String &) { return true; }
  int GET() { return sim::board.calendarCode; }
  void end() {}
  String getString() {
    return "{\"now\":" + std::to_string(sim::board.now() - 1) + ",\"tz\":" +
           std::to_string(sim::board.timezone) + ",\"ev\":" + sim::board.events + "}";
  }
};
inline struct SpiBus { void begin(int, int, int, int) {} void end() {} } SPI;
