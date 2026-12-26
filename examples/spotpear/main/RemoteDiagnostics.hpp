// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include "esp_err.h"
#include "SessionControl.hpp"
namespace spotpear {
struct RemoteStatus {
  bool display{}, touch_valid{}, audio_initialized{}, live_configured{}, wifi{}, busy{}, active{}, muted{};
  ViewState view{ViewState::offline};
  uint32_t touch_reads{}, touch_presses{}, mic_peak{}, played_samples{}, tx_drops{}, rx_drops{};
};
void remote_publish(const RemoteStatus &status);
void remote_capture_idle(); // main UI task only; capture never streams mic/camera
esp_err_t remote_start(); // call once after Wi-Fi acquires IP
bool remote_enabled();
} // namespace spotpear
