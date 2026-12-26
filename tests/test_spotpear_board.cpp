// SPDX-License-Identifier: Apache-2.0
#include "BoardPins.hpp"
#include <cassert>

int main() {
  using namespace spotpear;
  static_assert(kDisplayWidth == 240 && kDisplayHeight == 240);
  static_assert(kDisplayBacklightActiveLow && kDisplaySpiHz == 40'000'000);
  static_assert(kBootButton == 0);
  static_assert(kAudioSampleRate == 24000 && kAudioFrameSamples == 480);
  static_assert(kAudioMclk == 16 && kAudioBclk == 9 && kAudioWs == 45);
  static_assert(kAudioRx == 10 && kAudioTx == 8);
  static_assert(kCodecSda == 15 && kCodecScl == 14 && kAmpEnable == 46);
  static_assert(kDisplayClock == 4 && kDisplayMosi == 2 && kDisplayCs == 5);
  static_assert(kDisplayDc == 47 && kDisplayReset == 38 && kDisplayBacklight == 42);
  static_assert(kTouchSda == 11 && kTouchScl == 7 && kTouchIrq == 12 && kTouchReset == 6);
  assert(pins_are_unique());
}
