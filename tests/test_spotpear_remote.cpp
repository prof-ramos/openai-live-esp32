// SPDX-License-Identifier: Apache-2.0
#include "RemotePolicy.hpp"
#include <array>
#include <cassert>
#include <string>
using namespace spotpear;
int main() {
  const std::string token(64, 'a');
  assert(valid_diag_token(token.c_str(), token.size()));
  assert(!valid_diag_token(token.c_str(), 63));
  std::string invalid = token; invalid[18] = 'z';
  assert(!valid_diag_token(invalid.c_str(), invalid.size()));
  std::array<uint8_t, 32> a{}, b{};
  assert(equal_digest(a.data(), b.data()));
  b[31] = 1;
  assert(!equal_digest(a.data(), b.data()));
  assert(network_allowed(true, true, false, false, false)); // diagnostic Wi-Fi, no Live key
  assert(!network_allowed(true, false, false, false, false));
  assert(!network_allowed(false, true, true, true, true)); // no NVS
  assert(network_allowed(true, false, true, true, true)); // normal provisioned Live build
  assert(!voice_allowed(true, true, false, true)); // screen failed
  assert(voice_allowed(true, true, true, true));
}
