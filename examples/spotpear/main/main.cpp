// SPDX-License-Identifier: Apache-2.0
#include "Board.hpp"
#include "RemoteDiagnostics.hpp"
#include "RemotePolicy.hpp"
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
  if (!configured) return {board::wifi_ready(), false, false, false, false, false};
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
  const bool key_present = LIVE_API_KEY[0] != '\0';
  const bool wifi_present = LIVE_WIFI_PROFILE_COUNT > 0 && LIVE_WIFI_PROFILES[0].ssid[0] != '\0';
  const bool paired = remote_enabled();
  const bool screen_ok = board::view_init() == ESP_OK;
  bool audio_ready = false;
  if (!screen_ok) ESP_LOGE(tag, "Display unavailable; Live disabled");
  const bool should_network = wifi_present && network_allowed(nvs == ESP_OK, paired, key_present, screen_ok, amp_safe == ESP_OK);
  if (should_network) {
    initialize_time();
    if (amp_safe == ESP_OK) {
      audio_ready = board::audio_init() == ESP_OK;
      if (!audio_ready) ESP_LOGE(tag, "Audio initialization failed; Live disabled");
    }
    if (voice_allowed(nvs == ESP_OK, key_present, screen_ok, amp_safe == ESP_OK) && audio_ready) {
      static live_esp32_config_t cfg{};
      cfg.api_key = LIVE_API_KEY;
      cfg.model = LIVE_MODEL;
      cfg.instructions = "Converse em português do Brasil, de forma breve e natural.";
      cfg.audio_open = board::audio_open;
      cfg.audio_close = board::audio_close;
      cfg.read = board::audio_read;
      cfg.write = board::audio_write;
      cfg.output_starvations = board::audio_starvations;
      configured = live_esp32_init(&cfg) == ESP_OK;
      if (!configured) ESP_LOGE(tag, "Live SDK init failed");
    }
    // Shared Wi-Fi helper accepts status/network calls before Live initialization.
    // No network is initialized if neither diagnostics nor voice is provisioned.
    if (paired || configured) board::wifi_init();
  }
  if (amp_safe != ESP_OK) ESP_LOGE(tag, "Amplifier unavailable; voice disabled");
  if (nvs != ESP_OK) ESP_LOGW(tag, "NVS unavailable, kept unchanged");
  ESP_LOGI(tag, "Spotpear OS 2.0; explicit start only; configured=%d", configured);
  bool first = true, remote_attempted = false, remote_running = false;
  uint32_t touch_reads = 0, touch_presses = 0;
  bool observed_down = false;
  ViewState last{};
  for (;;) {
    const auto now = uint32_t(esp_timer_get_time() / 1000);
    const auto s = snapshot();
    dispatch(session.tick(s, now));
    const auto touch = screen_ok ? board::touch_sample() : spotpear::TouchSample{};
    if (touch.valid) {
      ++touch_reads;
      if (touch.down && !observed_down) ++touch_presses;
      observed_down = touch.down;
    }
    switch (gesture.update(touch)) {
    case Tap::toggle: dispatch(session.toggle(snapshot(), now)); break;
    case Tap::mute: dispatch(session.mute(snapshot())); break;
    case Tap::none: break;
    }
    const auto current = snapshot();
    const auto view = session.view(current);
    const bool changed = first || view != last;
    first = false; last = view;
    if (changed && screen_ok) board::view_render(view, configured, paired);
    if (screen_ok) board::view_tick();
    if (paired) {
      live_esp32_status_t live{};
      if (configured) live_esp32_status(&live);
      remote_publish({screen_ok, touch.valid, audio_ready, configured, current.network,
                      current.busy, current.active, current.muted, view, touch_reads, touch_presses,
                      live.mic_peak, live.played_samples, live.tx_queue_drops, live.rx_queue_drops});
      bool just_started = false;
      if (current.network && !remote_attempted) {
        remote_attempted = true;
        const auto result = remote_start();
        remote_running = result == ESP_OK;
        just_started = remote_running;
        if (!remote_running) ESP_LOGE(tag, "Diagnostic HTTPS unavailable: %s", esp_err_to_name(result));
      }
      if (remote_running && (changed || just_started) && !current.busy && !current.active && screen_ok) remote_capture_idle();
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
