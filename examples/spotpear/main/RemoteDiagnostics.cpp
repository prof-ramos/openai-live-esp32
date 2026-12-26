// SPDX-License-Identifier: Apache-2.0
#include "RemoteDiagnostics.hpp"
#include "RemotePolicy.hpp"
#include "Board.hpp"
#include "BoardPins.hpp"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_https_server.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mbedtls/sha256.h"
#include "spotpear_remote_secrets.h"
#include <cstdio>
#include <cstring>
#include <inttypes.h>

namespace spotpear {
namespace {
constexpr size_t frame_size = kDisplayWidth * kDisplayHeight * 2;
httpd_handle_t server{};
portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;
RemoteStatus last{};
SemaphoreHandle_t frame_lock{};
uint8_t *frame{}, *staging{};
uint32_t frame_revision{};
RemoteStatus read_status() {
  portENTER_CRITICAL(&status_lock);
  auto copy = last;
  portEXIT_CRITICAL(&status_lock);
  return copy;
}
const char *boolean(bool v) { return v ? "true" : "false"; }
const char *view_name(ViewState s) {
  switch (s) {
  case ViewState::offline: return "offline";
  case ViewState::unconfigured: return "unconfigured";
  case ViewState::ready: return "ready";
  case ViewState::connecting: return "connecting";
  case ViewState::active: return "active";
  case ViewState::muted: return "muted";
  case ViewState::stopping: return "stopping";
  case ViewState::error: return "error";
  }
  return "unknown";
}
esp_err_t respond(httpd_req_t *req, const char *status, const char *body) {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, body);
}
bool authorized(httpd_req_t *req) {
  char token[65]{};
  const auto n = httpd_req_get_hdr_value_len(req, "X-Spotpear-Diagnostic");
  if (n != 64 || httpd_req_get_hdr_value_str(req, "X-Spotpear-Diagnostic", token, sizeof(token)) != ESP_OK || !valid_diag_token(token, n)) return false;
  uint8_t digest[32]{};
  const bool ok = mbedtls_sha256(reinterpret_cast<const unsigned char *>(token), n, digest, 0) == 0 && equal_digest(digest, SPOTPEAR_REMOTE_DIGEST);
  // Token and digest are never returned or logged.
  return ok;
}
esp_err_t status_get(httpd_req_t *req) {
  if (!authorized(req)) return respond(req, "401 Unauthorized", "{\"error\":\"unauthorized\"}");
  const auto s = read_status();
  const auto *app = esp_app_get_description();
  const auto *part = esp_ota_get_running_partition();
  wifi_ap_record_t ap{};
  const bool ap_valid = esp_wifi_sta_get_ap_info(&ap) == ESP_OK;
  char sha[65]{};
  for (size_t i = 0; i < 32; ++i) snprintf(sha + i * 2, 3, "%02x", unsigned(app->app_elf_sha256[i]));
  char json[1024];
  const int n = snprintf(json, sizeof(json),
    "{\"schema\":1,\"elf_sha256\":\"%s\",\"partition\":\"%s\",\"uptime_ms\":%" PRIu64 ","
    "\"display\":%s,\"touch_valid\":%s,\"touch_reads\":%" PRIu32 ",\"touch_presses\":%" PRIu32 ",\"view\":\"%s\","
    "\"wifi\":%s,\"rssi\":%d,\"audio_initialized\":%s,\"live_configured\":%s,\"busy\":%s,\"active\":%s,\"muted\":%s,"
    "\"mic_peak\":%" PRIu32 ",\"played_samples\":%" PRIu32 ",\"tx_drops\":%" PRIu32 ",\"rx_drops\":%" PRIu32 ","
    "\"heap\":%u,\"internal_heap\":%u,\"internal_min\":%u,\"psram_free\":%u}",
    sha, part ? part->label : "unknown", uint64_t(esp_timer_get_time() / 1000),
    boolean(s.display), boolean(s.touch_valid), s.touch_reads, s.touch_presses, view_name(s.view), boolean(s.wifi), ap_valid ? int(ap.rssi) : 0,
    boolean(s.audio_initialized), boolean(s.live_configured), boolean(s.busy), boolean(s.active), boolean(s.muted),
    s.mic_peak, s.played_samples, s.tx_drops, s.rx_drops,
    unsigned(esp_get_free_heap_size()), unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
    unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)), unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
  if (n < 0 || size_t(n) >= sizeof(json)) return respond(req, "500 Internal Server Error", "{\"error\":\"status\"}");
  return respond(req, "200 OK", json);
}
esp_err_t screen_get(httpd_req_t *req) {
  if (!authorized(req)) return respond(req, "401 Unauthorized", "{\"error\":\"unauthorized\"}");
  const auto s = read_status();
  if (s.busy || s.active || !frame_lock) return respond(req, "503 Service Unavailable", "{\"error\":\"busy\"}");
  auto *copy = static_cast<uint8_t *>(heap_caps_malloc(frame_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!copy) return respond(req, "503 Service Unavailable", "{\"error\":\"memory\"}");
  if (xSemaphoreTake(frame_lock, pdMS_TO_TICKS(100)) != pdTRUE) { heap_caps_free(copy); return respond(req, "503 Service Unavailable", "{\"error\":\"busy\"}"); }
  const uint32_t revision = frame_revision;
  if (revision && frame) memcpy(copy, frame, frame_size);
  xSemaphoreGive(frame_lock);
  if (!revision) { heap_caps_free(copy); return respond(req, "503 Service Unavailable", "{\"error\":\"no_frame\"}"); }
  char rev[16]; snprintf(rev, sizeof(rev), "%" PRIu32, revision);
  httpd_resp_set_type(req, "application/octet-stream");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "X-Spotpear-Frame-Revision", rev);
  httpd_resp_set_hdr(req, "X-Spotpear-Frame-Format", "rgb565le;240x240");
  auto result = httpd_resp_send(req, reinterpret_cast<const char *>(copy), frame_size);
  heap_caps_free(copy);
  return result;
}
} // namespace
bool remote_enabled() { return SPOTPEAR_REMOTE_ENABLED; }
void remote_publish(const RemoteStatus &s) {
  portENTER_CRITICAL(&status_lock);
  last = s;
  portEXIT_CRITICAL(&status_lock);
}
void remote_capture_idle() {
  if (!remote_enabled() || !frame_lock || !staging) return;
  const auto s = read_status();
  if (!s.display || s.busy || s.active) return;
  if (board::view_capture(staging, frame_size) != ESP_OK) {
    if (xSemaphoreTake(frame_lock, pdMS_TO_TICKS(100)) == pdTRUE) { frame_revision = 0; xSemaphoreGive(frame_lock); }
    return;
  }
  if (xSemaphoreTake(frame_lock, pdMS_TO_TICKS(100)) != pdTRUE) return;
  auto *previous = frame; frame = staging; staging = previous;
  if (++frame_revision == 0) ++frame_revision;
  xSemaphoreGive(frame_lock);
}
esp_err_t remote_start() {
  if (!remote_enabled() || server) return ESP_ERR_INVALID_STATE;
  frame_lock = xSemaphoreCreateMutex();
  frame = static_cast<uint8_t *>(heap_caps_malloc(frame_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  staging = static_cast<uint8_t *>(heap_caps_malloc(frame_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  // Telemetry is valuable even if the frame buffer is unavailable.
  if (!frame || !staging || !frame_lock) {
    if (frame) heap_caps_free(frame);
    if (staging) heap_caps_free(staging);
    frame = staging = nullptr;
    if (frame_lock) vSemaphoreDelete(frame_lock);
    frame_lock = nullptr;
  }
  httpd_ssl_config_t cfg = HTTPD_SSL_CONFIG_DEFAULT();
  cfg.port_secure = 8443;
  cfg.httpd.max_open_sockets = 2;
  cfg.httpd.recv_wait_timeout = 3;
  cfg.httpd.send_wait_timeout = 3;
  cfg.tls_handshake_timeout_ms = 5000;
  cfg.servercert = reinterpret_cast<const uint8_t *>(SPOTPEAR_REMOTE_CERT);
  cfg.servercert_len = sizeof(SPOTPEAR_REMOTE_CERT);
  cfg.prvtkey_pem = reinterpret_cast<const uint8_t *>(SPOTPEAR_REMOTE_KEY);
  cfg.prvtkey_len = sizeof(SPOTPEAR_REMOTE_KEY);
  auto err = httpd_ssl_start(&server, &cfg);
  if (err == ESP_OK) {
    httpd_uri_t status{}; status.uri = "/v1/status"; status.method = HTTP_GET; status.handler = status_get;
    httpd_uri_t screen{}; screen.uri = "/v1/screen"; screen.method = HTTP_GET; screen.handler = screen_get;
    err = httpd_register_uri_handler(server, &status);
    if (err == ESP_OK) err = httpd_register_uri_handler(server, &screen);
    if (err == ESP_OK) return ESP_OK;
    httpd_ssl_stop(server); server = nullptr;
  }
  if (frame) heap_caps_free(frame);
  if (staging) heap_caps_free(staging);
  if (frame_lock) vSemaphoreDelete(frame_lock);
  frame = staging = nullptr; frame_lock = nullptr;
  return err;
}
} // namespace spotpear
