// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
namespace spotpear {
inline bool valid_diag_token(const char *token, std::size_t n) {
  if (!token || n != 64) return false;
  for (std::size_t i = 0; i < n; ++i)
    if (!((token[i] >= '0' && token[i] <= '9') || (token[i] >= 'a' && token[i] <= 'f')))
      return false;
  return true;
}
inline bool equal_digest(const uint8_t *a, const uint8_t *b) {
  volatile uint8_t diff = 0;
  for (std::size_t i = 0; i < 32; ++i) diff = uint8_t(diff | (a[i] ^ b[i]));
  return diff == 0;
}
constexpr bool voice_allowed(bool nvs, bool live_key, bool screen, bool amp) {
  return nvs && live_key && screen && amp;
}
constexpr bool network_allowed(bool nvs, bool paired, bool live_key, bool screen, bool amp) {
  return nvs && (paired || voice_allowed(nvs, live_key, screen, amp));
}
} // namespace spotpear
