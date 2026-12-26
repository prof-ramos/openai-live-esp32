// SPDX-License-Identifier: Apache-2.0
#include "Touch.hpp"
#include <cassert>
using namespace spotpear;
int main() {
  const uint8_t press[]{1, 0, 120, 0, 120};
  const uint8_t release[]{0, 0, 0, 0, 0};
  const uint8_t out[]{1, 1, 1, 0, 110};
  const uint8_t invalid[]{0xff, 0, 0, 0, 0};
  auto sample = parse_touch(press, sizeof(press));
  assert(sample.valid && sample.down && sample.x == 120 && sample.y == 120);
  assert(!parse_touch(out, sizeof(out)).valid);
  assert(!parse_touch(invalid, sizeof(invalid)).valid);
  TouchGesture g;
  assert(g.update(sample) == Tap::none);
  assert(g.update(sample) == Tap::none);
  assert(g.update(parse_touch(release, sizeof(release))) == Tap::toggle);
  assert(g.update(parse_touch(release, sizeof(release))) == Tap::none);
  assert(g.update(sample) == Tap::none);
  assert(g.update({}) == Tap::none); // bus fault cancels, not a tap
  assert(g.update(parse_touch(release, sizeof(release))) == Tap::none);
  assert(g.update({true, true, 120, 180}) == Tap::none);
  assert(g.update({true, false, 0, 0}) == Tap::mute);
  assert(g.update(sample) == Tap::none);
  assert(g.update({true, true, 120, 180}) == Tap::none);
  assert(g.update({true, false, 0, 0}) == Tap::none);
}
