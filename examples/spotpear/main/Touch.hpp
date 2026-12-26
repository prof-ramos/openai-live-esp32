// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>

namespace spotpear {
struct TouchSample { bool valid{}, down{}; int x{}, y{}; };
// CST816-family finger count and coordinate registers starting at 0x02.
inline TouchSample parse_touch(const uint8_t *p, std::size_t n) {
  if (!p || n < 5 || p[0] > 1) return {};
  if (!p[0]) return {true, false, 0, 0};
  int x = (int(p[1] & 0xf) << 8) | p[2];
  int y = (int(p[3] & 0xf) << 8) | p[4];
  if (x >= 240 || y >= 240) return {};
  return {true, true, x, y};
}
enum class Tap { none, toggle, mute };
class TouchGesture {
public:
  Tap update(TouchSample s) {
    if (!s.valid) { cancelled_ = true; target_ = Tap::none; return Tap::none; }
    if (!s.down) {
      const Tap result = cancelled_ ? Tap::none : target_;
      pressed_ = cancelled_ = false;
      target_ = Tap::none;
      return result;
    }
    const auto hit = zone(s.x, s.y);
    if (!pressed_) { pressed_ = true; target_ = hit; }
    else if (hit != target_) cancelled_ = true;
    return Tap::none;
  }
private:
  static Tap zone(int x, int y) {
    if (x < 58 || x >= 182) return Tap::none;
    if (y >= 96 && y < 144) return Tap::toggle;
    if (y >= 160 && y < 200) return Tap::mute;
    return Tap::none;
  }
  bool pressed_{}, cancelled_{};
  Tap target_{Tap::none};
};
} // namespace spotpear
