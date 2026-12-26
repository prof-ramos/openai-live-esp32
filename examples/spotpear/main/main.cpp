// SPDX-License-Identifier: Apache-2.0
#include "Board.hpp"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "live_voice_secrets.h"
#include "nvs_flash.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/time.h>

namespace {
using namespace spotpear;
SessionControl session;
TouchGesture gesture;
bool configured = false;
constexpr const char *tag = "SpotpearOS2";
void initialize_time() {
  setenv("TZ", "UTC0", 1);
  tzset();
  const auto *app = esp_app_get_description();
  struct tm built{};
  char stamp[64];
  snprintf(stamp, sizeof(stamp), "%s %s", app->date, app->time);
  if (strptime(stamp, "%b %d %Y %H:%M:%S", &built)) {
    const time_t lower = mktime(&built);
    if (time(nullptr) < lower) {
      timeval now{lower, 0};
      settimeofday(&now, nullptr);
    }
  }
}
Snapshot snapshot() {
  if (!configured) return {};
  live_esp32_status_t status{};
  live_esp32_status(&status);
  return {board::wifi_ready(), true, status.busy, status.active, status.muted, status.finalized};
}
void dispatch(Action action) {
  switch (action) {
  case Action::start:
    if (!configured || !board::wifi_ready() || live_esp32_start() != ESP_OK)
      session.start_failed();
    break;
  case Action::stop: if (configured) live_esp32_stop(); break;
  case Action::mute: if (configured) live_esp32_mute(true); break;
  case Action::unmute: if (configured) live_esp32_mute(false); break;
  case Action::none: break;
  }
}
} // namespace
extern "C" void app_main() {
  const auto amp_safe = board::audio_hold_off();
  const auto nvs = nvs_flash_init(); // Never erase existing NVS automatically.
  const bool provisioned = LIVE_API_KEY[0] != '\0' && LIVE_WIFI_PROFILE_COUNT > 0 && LIVE_WIFI_PROFILES[0].ssid[0] != '\0';
  const auto screen = board::view_init();
  if (screen != ESP_OK) {
    ESP_LOGE(tag, "Display init failed: %s", esp_err_to_name(screen));
    return; // fail closed: no microphone/network without visible controls
  }
  if (provisioned && nvs == ESP_OK && amp_safe == ESP_OK) {
    initialize_time();
    const auto audio = board::audio_init();
    if (audio == ESP_OK) {
      static live_esp32_config_t cfg{};
      cfg.api_key = LIVE_API_KEY;
      cfg.model = LIVE_MODEL;
      cfg.instructions = "Converse em português do Brasil, de forma breve e natural.";
      // Explicit user Start only. No camera, tools, preconnection, speech wake,
      // hosted search, priority backend, or idle microphone streaming.
      cfg.audio_open = board::audio_open;
      cfg.audio_close = board::audio_close;
      cfg.read = board::audio_read;
      cfg.write = board::audio_write;
      cfg.output_starvations = board::audio_starvations;
      if (live_esp32_init(&cfg) == ESP_OK) {
        configured = true;
        board::wifi_init();
      } else ESP_LOGE(tag, "Live SDK init failed");
    } else ESP_LOGE(tag, "Audio init failed: %s", esp_err_to_name(audio));
  }
  if (amp_safe != ESP_OK) ESP_LOGE(tag, "Amplifier unavailable; voice disabled");
  if (nvs != ESP_OK) ESP_LOGW(tag, "NVS unavailable, kept unchanged");
  ESP_LOGI(tag, "Spotpear OS 2.0; explicit start only; configured=%d", configured);
  bool first = true;
  ViewState last{};
  for (;;) {
    const auto now = uint32_t(esp_timer_get_time() / 1000);
    const auto s = snapshot();
    dispatch(session.tick(s, now));
    switch (gesture.update(board::touch_sample())) {
    case Tap::toggle: dispatch(session.toggle(snapshot(), now)); break;
    case Tap::mute: dispatch(session.mute(snapshot())); break;
    case Tap::none: break;
    }
    const auto view = session.view(snapshot());
    if (first || view != last) { first = false; last = view; board::view_render(view, configured); }
    board::view_tick();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
