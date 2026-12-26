// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <array>
#include <cstddef>

namespace spotpear {
// Target: Spotpear ESP32-S3 N16R8 1.28-inch BOX. These values record
// the published board mapping; they do not initialize hardware.
inline constexpr int kDisplayWidth = 240;
inline constexpr int kDisplayHeight = 240;
inline constexpr int kDisplayClock = 4;
inline constexpr int kDisplayMosi = 2;
inline constexpr int kDisplayCs = 5;
inline constexpr int kDisplayDc = 47;
inline constexpr int kDisplayReset = 38;
inline constexpr int kDisplayBacklight = 42;
inline constexpr bool kDisplayBacklightActiveLow = true;
inline constexpr int kDisplaySpiHz = 40'000'000;

inline constexpr int kTouchSda = 11;
inline constexpr int kTouchScl = 7;
inline constexpr int kTouchIrq = 12;
inline constexpr int kTouchReset = 6;

inline constexpr int kAudioSampleRate = 24'000;
inline constexpr std::size_t kAudioFrameSamples = kAudioSampleRate / 50;
inline constexpr int kAudioMclk = 16;
inline constexpr int kAudioBclk = 9;
inline constexpr int kAudioWs = 45;
inline constexpr int kAudioRx = 10; // ESP input, codec DOUT.
inline constexpr int kAudioTx = 8;  // ESP output, codec DIN.
inline constexpr int kCodecSda = 15;
inline constexpr int kCodecScl = 14;
inline constexpr int kAmpEnable = 46;
inline constexpr int kBootButton = 0;

constexpr bool pins_are_unique() {
  constexpr std::array pins{
      kDisplayClock, kDisplayMosi, kDisplayCs, kDisplayDc, kDisplayReset,
      kDisplayBacklight, kTouchSda, kTouchScl, kTouchIrq, kTouchReset,
      kAudioMclk, kAudioBclk, kAudioWs, kAudioRx, kAudioTx, kCodecSda,
      kCodecScl, kAmpEnable, kBootButton};
  for (std::size_t i = 0; i < pins.size(); ++i) {
    for (std::size_t j = i + 1; j < pins.size(); ++j) {
      if (pins[i] == pins[j])
        return false;
    }
  }
  return true;
}
static_assert(pins_are_unique(), "Spotpear peripheral pin collision");
} // namespace spotpear
