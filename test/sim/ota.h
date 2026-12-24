#pragma once
// Exercise the real GitHub URL selection, Location parsing and rollback
// bookkeeping. Stop at the ESP-IDF transport and partition boundaries.
#include "hardware.h"
namespace sim {
struct Response { int code; String location; };
struct Ota {
  std::map<String, Response> replies;
  std::vector<String> requests;
  std::vector<int> timeouts;
  uint32_t delayMs = 0;
  std::map<String, String> news;  // by file name
  std::vector<String> newsRequests;
  String download;
  bool downloadOnline = false;
  bool complete = true;
  bool probation = false;  // the running image hasn't been marked valid yet
  int received = 0;
  // Reports never leave the test. Keep each body and its headers.
  std::vector<String> reports;
  std::map<String, String> headers;
  String body;
  int reportCode = 200;
};
inline Ota ota;
struct Restart {};
}  // namespace sim

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_HTTPS_OTA_IN_PROGRESS = 1;
constexpr int HTTP_METHOD_HEAD = 1, HTTP_EVENT_ON_HEADER = 2;
constexpr int HTTP_METHOD_GET = 3, HTTP_EVENT_ON_DATA = 4, HTTP_METHOD_POST = 5;
inline const char *esp_err_to_name(int) { return "error"; }
inline void esp_crt_bundle_attach() {}
struct esp_http_client_event_t {
  int event_id;
  const char *header_key, *header_value;
  void *user_data = nullptr;
  const void *data = nullptr;
  int data_len = 0;
};
struct esp_http_client_config_t {
  const char *url;
  int method, timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect, keep_alive_enable;
  void (*crt_bundle_attach)();
  esp_err_t (*event_handler)(esp_http_client_event_t *);
  void *user_data;
};
using esp_http_client_handle_t = const esp_http_client_config_t *;
inline esp_http_client_handle_t esp_http_client_init(esp_http_client_handle_t c) { return c; }
inline void esp_http_client_set_header(esp_http_client_handle_t, const char *k, const char *v) { sim::ota.headers[k] = v; }
inline void esp_http_client_set_post_field(esp_http_client_handle_t, const char *p, int n) { sim::ota.body = String(p, n); }
inline int esp_http_client_perform(esp_http_client_handle_t c) {
  if (c->method == HTTP_METHOD_POST) {
    assert(c->disable_auto_redirect && c->crt_bundle_attach && c->timeout_ms <= 5000);
    assert(sim::board.wifiActive && !strcmp(c->url, "https://us.i.posthog.com/i/v1/analytics/events"));
    sim::ota.reports.push_back(sim::ota.body);
    return sim::ota.reportCode ? ESP_OK : ESP_FAIL;
  }
  if (c->method == HTTP_METHOD_GET && strstr(c->url, "/news-")) {
    assert(!c->disable_auto_redirect && c->crt_bundle_attach && c->timeout_ms <= 5000 && c->buffer_size >= 4096);
    assert(sim::board.wifiActive);
    sim::ota.newsRequests.emplace_back(c->url);
    const auto &text = sim::ota.news[strrchr(c->url, '/') + 1];
    for (size_t i = 0; i < text.size(); i += 53) {
      esp_http_client_event_t e{HTTP_EVENT_ON_DATA, nullptr, nullptr, c->user_data,
                                text.data() + i, (int)min<size_t>(53, text.size() - i)};
      c->event_handler(&e);
    }
    return ESP_OK;
  }
  if (c->method == HTTP_METHOD_GET) {
    assert(c->disable_auto_redirect && c->crt_bundle_attach && c->timeout_ms <= 5000);
    auto &d = sim::board;
    const String url = c->url;
    d.weatherRequests.push_back(url);
    const String *data = nullptr;
    if (url.startsWith("https://ipwho.is/?")) data = &d.ipLocation;
    if (url.startsWith("https://geocoding-api.open-meteo.com/v1/search?")) data = &d.cityResults;
    if (url.startsWith("https://api.open-meteo.com/v1/forecast?")) data = &d.forecast;
    assert(data);
    // Exercise fragmented JSON, including boundaries inside UTF-8 sequences.
    for (size_t i = 0; i < data->size(); i += 37) {
      esp_http_client_event_t e{HTTP_EVENT_ON_DATA, nullptr, nullptr, c->user_data,
                                data->data() + i, (int)min<size_t>(37, data->size() - i)};
      if (c->event_handler(&e) != ESP_OK) return ESP_FAIL;
    }
    return d.weatherCode ? ESP_OK : ESP_FAIL;
  }
  assert(c->method == HTTP_METHOD_HEAD && c->disable_auto_redirect && c->crt_bundle_attach);
  sim::board.updates++;
  sim::ota.requests.emplace_back(c->url);
  sim::ota.timeouts.push_back(c->timeout_ms);
  delay(sim::ota.delayMs);
  const auto &reply = sim::ota.replies[c->url];
  if (!reply.location.empty()) {
    esp_http_client_event_t event{HTTP_EVENT_ON_HEADER, "location", reply.location.c_str()};
    c->event_handler(&event);
  }
  return reply.code ? ESP_OK : ESP_FAIL;
}
inline int esp_http_client_get_status_code(esp_http_client_handle_t c) {
  if (c->method == HTTP_METHOD_POST) return sim::ota.reportCode;
  if (strstr(c->url, "/news-")) return sim::ota.news.count(strrchr(c->url, '/') + 1) && !sim::ota.news[strrchr(c->url, '/') + 1].empty() ? 200 : 404;
  return c->method == HTTP_METHOD_GET ? sim::board.weatherCode : sim::ota.replies[c->url].code;
}
inline void esp_http_client_cleanup(esp_http_client_handle_t) {}

using esp_ota_img_states_t = int;
constexpr int ESP_OTA_IMG_PENDING_VERIFY = 1, ESP_OTA_IMG_VALID = 2;
inline int esp_ota_get_running_partition() { return 0; }
inline int esp_ota_get_state_partition(int, int *state) {
  *state = sim::ota.probation ? ESP_OTA_IMG_PENDING_VERIFY : ESP_OTA_IMG_VALID;
  return ESP_OK;
}
inline int esp_ota_mark_app_valid_cancel_rollback() {
  sim::ota.probation = false;
  return ESP_OK;
}
struct esp_https_ota_config_t { esp_http_client_handle_t http_config; };
using esp_https_ota_handle_t = const esp_https_ota_config_t *;
inline int esp_https_ota_begin(esp_https_ota_handle_t cfg, esp_https_ota_handle_t *out) {
  assert(cfg->http_config->crt_bundle_attach);
  sim::ota.download = cfg->http_config->url;
  sim::ota.downloadOnline = sim::board.wifiActive;
  *out = cfg;
  return ESP_OK;
}
inline int esp_https_ota_perform(esp_https_ota_handle_t) {
#ifdef __EMSCRIPTEN__
  if (sim::ota.received < 100) {
    delay(180);
    sim::ota.received += 25;
    return ESP_ERR_HTTPS_OTA_IN_PROGRESS;
  }
#endif
  return ESP_OK;
}
inline int esp_https_ota_get_image_size(esp_https_ota_handle_t) { return 100; }
inline int esp_https_ota_get_image_len_read(esp_https_ota_handle_t) { return sim::ota.received; }
inline bool esp_https_ota_is_complete_data_received(esp_https_ota_handle_t) { return sim::ota.complete; }
inline int esp_https_ota_finish(esp_https_ota_handle_t) { return ESP_OK; }
inline void esp_https_ota_abort(esp_https_ota_handle_t) {}
[[noreturn]] inline void esp_restart() { throw sim::Restart{}; }
