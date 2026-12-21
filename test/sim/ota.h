#pragma once
// Exercise the real GitHub URL selection, Location parsing and rollback
// bookkeeping. Stop at the ESP-IDF transport and partition boundaries.
#include "hardware.h"
namespace sim {
struct Response { int code; String location; };
struct Ota {
  std::map<String, Response> replies;
  std::vector<String> requests;
  String download;
  bool complete = true;
};
inline Ota ota;
struct Restart {};
}  // namespace sim

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_HTTPS_OTA_IN_PROGRESS = 1;
constexpr int HTTP_METHOD_HEAD = 1, HTTP_EVENT_ON_HEADER = 2;
inline const char *esp_err_to_name(int) { return "error"; }
inline void esp_crt_bundle_attach() {}
struct esp_http_client_event_t { int event_id; const char *header_key, *header_value; };
struct esp_http_client_config_t {
  const char *url;
  int method, timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect, keep_alive_enable;
  void (*crt_bundle_attach)();
  esp_err_t (*event_handler)(esp_http_client_event_t *);
};
using esp_http_client_handle_t = const esp_http_client_config_t *;
inline esp_http_client_handle_t esp_http_client_init(esp_http_client_handle_t c) { return c; }
inline int esp_http_client_perform(esp_http_client_handle_t c) {
  assert(c->method == HTTP_METHOD_HEAD && c->disable_auto_redirect && c->crt_bundle_attach);
  sim::board.updates++;
  sim::ota.requests.emplace_back(c->url);
  const auto &reply = sim::ota.replies[c->url];
  if (!reply.location.empty()) {
    esp_http_client_event_t event{HTTP_EVENT_ON_HEADER, "location", reply.location.c_str()};
    c->event_handler(&event);
  }
  return reply.code ? ESP_OK : ESP_FAIL;
}
inline int esp_http_client_get_status_code(esp_http_client_handle_t c) { return sim::ota.replies[c->url].code; }
inline void esp_http_client_cleanup(esp_http_client_handle_t) {}

using esp_ota_img_states_t = int;
constexpr int ESP_OTA_IMG_PENDING_VERIFY = 1;
inline int esp_ota_get_running_partition() { return 0; }
inline int esp_ota_get_state_partition(int, int *) { return ESP_FAIL; }
inline void esp_ota_mark_app_valid_cancel_rollback() {}
struct esp_https_ota_config_t { esp_http_client_handle_t http_config; };
using esp_https_ota_handle_t = const esp_https_ota_config_t *;
inline int esp_https_ota_begin(esp_https_ota_handle_t cfg, esp_https_ota_handle_t *out) {
  assert(cfg->http_config->crt_bundle_attach);
  sim::ota.download = cfg->http_config->url;
  *out = cfg;
  return ESP_OK;
}
inline int esp_https_ota_perform(esp_https_ota_handle_t) { return ESP_OK; }
inline int esp_https_ota_get_image_size(esp_https_ota_handle_t) { return 1; }
inline int esp_https_ota_get_image_len_read(esp_https_ota_handle_t) { return 1; }
inline bool esp_https_ota_is_complete_data_received(esp_https_ota_handle_t) { return sim::ota.complete; }
inline int esp_https_ota_finish(esp_https_ota_handle_t) { return ESP_OK; }
inline void esp_https_ota_abort(esp_https_ota_handle_t) {}
[[noreturn]] inline void esp_restart() { throw sim::Restart{}; }
