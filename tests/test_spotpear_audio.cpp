// SPDX-License-Identifier: Apache-2.0
#include "AudioFormat.hpp"
#include <cassert>
#include <cstdint>
int main() {
  int16_t mono[]{INT16_MIN, 0, INT16_MAX};
  int16_t stereo[6]{};
  spotpear::duplicate_mono(mono, stereo, 3);
  assert(stereo[0] == INT16_MIN && stereo[1] == INT16_MIN);
  assert(stereo[2] == 0 && stereo[3] == 0);
  assert(stereo[4] == INT16_MAX && stereo[5] == INT16_MAX);
  int16_t input[]{-300, 32000, 12345, -32768, INT16_MAX, 0};
  spotpear::pick_left(input, mono, 3);
  assert(mono[0] == -300 && mono[1] == 12345 && mono[2] == INT16_MAX);
  spotpear::pick_left(input, mono, 0);
  assert(mono[2] == INT16_MAX);
}
