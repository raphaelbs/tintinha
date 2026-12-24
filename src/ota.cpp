// Over-the-air updates from GitHub Releases.
//
// Check: HEAD github.com/<repo>/releases/latest answers with a redirect to
//        .../releases/tag/vX.Y.Z, which gives the newest version in one request.
// Install: esp_https_ota writes .../releases/download/vX.Y.Z/firmware.bin to the
//        spare app slot and boots it. The new firmware runs "on probation": it only
//        marks itself good right before its first deep sleep. If it crashes or resets
//        before that, the bootloader goes back to the previous firmware. That one finds
//        the "pending" version still in flash and doesn't install it again.
#include <Arduino.h>
#include <new>
#include <Preferences.h>
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_ota_ops.h"
#include "app.h"
#include "fw_version.h"

// During the rename, GitHub returns 404 for the new path. Once the move
// lands, the first HEAD goes straight to the release tag in one request.
static constexpr const char *REPO = "raphaelbs/tintinha";
static constexpr const char *OLD_REPO = "raphaelbs/meeting-badge";
static const char *releaseRepo = REPO;

// Keep the new firmware on probation until otaMarkGood() (Arduino's hook).
bool verifyRollbackLater() { return true; }

const char *fwVersion() { return FW_VERSION; }

// "1.4.2+dev" -> 1004002 (patch/minor below 1000). Anything unreadable -> 0.
static uint32_t versionNumber(const char *v) {
  unsigned a = 0, b = 0, c = 0;
  if (*v == 'v') v++;
  if (sscanf(v, "%u.%u.%u", &a, &b, &c) < 1) return 0;
  return a * 1000000u + min(b, 999u) * 1000u + min(c, 999u);
}

bool otaIsNewer(const char *latest) {
  return versionNumber(latest) > versionNumber(FW_VERSION);
}

bool otaOnProbation() {
  esp_ota_img_states_t s;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY;
}

// After a boot: was the update we installed rolled back? An update that is still
// on probation leaves "pending" alone, or the old firmware wouldn't know it failed.
void otaBootCheck() {
  Preferences p;
  if (!p.begin("ota", false)) return;
  const String pending = p.getString("pending", "");
  if (pending.length()) {
    if (versionNumber(pending.c_str()) == versionNumber(FW_VERSION)) {
      if (otaOnProbation()) {
        p.end();
        return;
      }
      LOG("updated to %s\n", FW_VERSION);
    } else {
      LOG("update to %s failed, back on %s\n", pending.c_str(), FW_VERSION);
      p.putString("bad", pending);
      telemetry::note(telemetry::Stat::UpdateRolledBack);
    }
    p.remove("pending");
  }
  p.end();
}

void otaMarkGood() {
  if (!otaOnProbation() || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;
  LOG("firmware %s marked good\n", FW_VERSION);
  otaBootCheck();  // no longer on probation: clears "pending"
}

static char locationTag[24];

static esp_err_t onHeader(esp_http_client_event_t *e) {
  if (e->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(e->header_key, "Location") == 0) {
    const char *t = strstr(e->header_value, "/releases/tag/v");
    if (t) strlcpy(locationTag, t + strlen("/releases/tag/v"), sizeof locationTag);
  }
  return ESP_OK;
}

static int checkRelease(const char *repo, int timeoutMs) {
  char url[96];
  snprintf(url, sizeof url, "https://github.com/%s/releases/latest", repo);
  esp_http_client_config_t c = {};
  c.url = url;
  c.method = HTTP_METHOD_HEAD;
  c.disable_auto_redirect = true;
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.event_handler = onHeader;
  c.timeout_ms = timeoutMs;
  c.buffer_size = 2048;
  locationTag[0] = 0;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  if (!h) return 0;
  const esp_err_t err = esp_http_client_perform(h);
  const int status = esp_http_client_get_status_code(h);
  esp_http_client_cleanup(h);
  LOG("%s latest release: HTTP %d, %s\n", repo, status, locationTag[0] ? locationTag : "none");
  return err == ESP_OK ? status : 0;
}

// Only try the old name while the new repository doesn't exist. Use the
// same repository for the version check and its matching firmware download.
bool otaLatest(char *out, size_t n, int timeoutMs) {
  releaseRepo = REPO;
  int status = checkRelease(releaseRepo, timeoutMs);
  if (status == 404) {
    releaseRepo = OLD_REPO;
    status = checkRelease(releaseRepo, timeoutMs);
  }
  if (status < 300 || status >= 400 || !locationTag[0]) return false;
  strlcpy(out, locationTag, n);
  return true;
}

struct NewsFile {
  char text[3072];
  size_t used = 0;
};

static esp_err_t onNews(esp_http_client_event_t *e) {
  if (e->event_id != HTTP_EVENT_ON_DATA) return ESP_OK;
  auto &file = *static_cast<NewsFile *>(e->user_data);
  // The newest versions come first, so a long history can lose its end.
  const size_t n = min((size_t)e->data_len, sizeof file.text - 1 - file.used);
  memcpy(file.text + file.used, e->data, n);
  file.used += n;
  return ESP_OK;
}

// news-pt.txt and its siblings hold a version on its own line, then one line per
// change. Collect everything between the installed version and the new one.
bool otaNews(const char *version, News &news) {
  static const char *const codes[] = {"en", "pt", "es", "fr", "de", "zh"};
  static_assert(sizeof codes / sizeof codes[0] == LANG_COUNT);
  news.shown = news.total = 0;
  auto *file = new (std::nothrow) NewsFile;
  if (!file) return false;
  char url[128];
  snprintf(url, sizeof url, "https://github.com/%s/releases/download/v%s/news-%s.txt", releaseRepo, version, codes[cfg.lang]);
  esp_http_client_config_t c = {};
  c.url = url;
  c.method = HTTP_METHOD_GET;
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.event_handler = onNews;
  c.user_data = file;
  c.timeout_ms = 4000;
  c.buffer_size = 4096;  // the redirect to GitHub's file host has a long signed URL
  c.buffer_size_tx = 2048;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  const bool ok = h && esp_http_client_perform(h) == ESP_OK && esp_http_client_get_status_code(h) == 200;
  if (h) esp_http_client_cleanup(h);
  LOG("news for %s: %s, %d bytes\n", version, ok ? "ok" : "none", (int)file->used);
  if (ok) {
    file->text[file->used] = 0;
    const bool cut = file->used == sizeof file->text - 1;
    uint32_t entry = 0;
    for (char *line = file->text, *end; *line; line = end) {
      end = line + strcspn(line, "\r\n");
      if (cut && !*end) break;
      if (*end) *end++ = 0;
      end += strspn(end, "\r\n");
      unsigned a, b, patch;
      char rest;
      if (sscanf(line, "%u.%u.%u%c", &a, &b, &patch, &rest) == 3) {
        entry = versionNumber(line);
        if (entry <= versionNumber(FW_VERSION)) break;
      } else if (entry && entry <= versionNumber(version)) {
        if (news.shown < News::MAX) {
          strlcpy(news.lines[news.shown], line, sizeof news.lines[0]);
          utf8Trim(news.lines[news.shown++]);
        }
        ++news.total;
      }
    }
  }
  delete file;
  return news.total;
}

bool otaIsBad(const char *version) {
  Preferences p;
  if (!p.begin("ota", true)) return false;
  const bool bad = p.getString("bad", "") == version;
  p.end();
  return bad;
}

// Needs Wi-Fi. Returns only on failure; on success the badge restarts into the new version.
bool otaInstall(const char *version, void (*progress)(int pct)) {
  char url[128];
  snprintf(url, sizeof url, "https://github.com/%s/releases/download/v%s/firmware.bin", releaseRepo, version);
  esp_http_client_config_t c = {};
  c.url = url;
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.timeout_ms = 20000;
  c.keep_alive_enable = true;
  c.buffer_size = 4096;     // the redirect to GitHub's file host has a long signed URL
  c.buffer_size_tx = 2048;
  esp_https_ota_config_t oc = {};
  oc.http_config = &c;
  esp_https_ota_handle_t h = nullptr;
  LOG("downloading %s\n", url);
  esp_err_t err = esp_https_ota_begin(&oc, &h);
  if (err != ESP_OK) {
    LOG("update: begin failed (%s)\n", esp_err_to_name(err));
    telemetry::note(telemetry::Stat::UpdateFailed);
    return false;
  }
  int shown = -1;
  while ((err = esp_https_ota_perform(h)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
    const int size = esp_https_ota_get_image_size(h);
    const int pct = size > 0 ? (int)(100LL * esp_https_ota_get_image_len_read(h) / size) : 0;
    if (progress && pct / 25 != shown) {
      shown = pct / 25;
      progress(pct);
    }
  }
  if (err == ESP_OK && esp_https_ota_is_complete_data_received(h)) {
    err = esp_https_ota_finish(h);
  } else {
    esp_https_ota_abort(h);
    if (err == ESP_OK) err = ESP_FAIL;
  }
  if (err != ESP_OK) {
    LOG("update failed (%s)\n", esp_err_to_name(err));
    telemetry::note(telemetry::Stat::UpdateFailed);
    return false;
  }
  Preferences p;
  if (p.begin("ota", false)) {
    p.putString("pending", version);
    p.end();
  }
  LOG("update written, restarting into %s\n", version);
  Serial.flush();
  esp_restart();
}
