// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
namespace spotpear {
// The board uses a single microphone. Bring-up must verify the left slot
// on physical hardware; do not average an unverified second slot.
inline void pick_left(const int16_t *stereo, int16_t *mono, std::size_t count) {
  for (std::size_t i = 0; i < count; ++i) mono[i] = stereo[2 * i];
}
inline void duplicate_mono(const int16_t *mono, int16_t *stereo, std::size_t count) {
  for (std::size_t i = 0; i < count; ++i) {
    stereo[2 * i] = stereo[2 * i + 1] = mono[i];
  }
}
} // namespace spotpear
