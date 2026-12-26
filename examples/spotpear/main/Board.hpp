// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "SessionControl.hpp"
#include "StandaloneWifi.hpp"
#include "Touch.hpp"
#include "live_esp32.h"
namespace board {
esp_err_t audio_hold_off();
esp_err_t audio_init();
esp_err_t audio_open(void *);
void audio_close(void *);
esp_err_t audio_read(void *, int16_t *, size_t);
esp_err_t audio_write(void *, const int16_t *, size_t);
uint32_t audio_starvations(void *);
esp_err_t view_init();
void view_render(spotpear::ViewState, bool configured, bool diagnostics);
spotpear::TouchSample touch_sample();
void view_tick();
esp_err_t view_capture(uint8_t *, size_t);
} // namespace board
