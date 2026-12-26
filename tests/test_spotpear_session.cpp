// SPDX-License-Identifier: Apache-2.0
#include "SessionControl.hpp"
#include <cassert>

using spotpear::Action;
using spotpear::SessionControl;
using spotpear::Snapshot;
using spotpear::ViewState;

int main() {
  SessionControl c;
  Snapshot s{};
  assert(c.view(s) == ViewState::offline);
  assert(c.toggle(s, 0) == Action::none);
  s.network = true;
  assert(c.view(s) == ViewState::unconfigured);
  assert(c.toggle(s, 1) == Action::none);
  s.configured = true;
  assert(c.view(s) == ViewState::ready);
  assert(c.toggle(s, 10) == Action::start);
  assert(c.view(s) == ViewState::connecting);
  assert(c.tick(s, 20) == Action::none);
  s.busy = true;
  assert(c.tick(s, 30) == Action::none);
  s.active = true;
  assert(c.tick(s, 40) == Action::none);
  assert(c.view(s) == ViewState::active);
  assert(c.mute(s) == Action::mute);
  s.muted = true;
  assert(c.view(s) == ViewState::muted);
  assert(c.mute(s) == Action::unmute);
  s.network = false;
  assert(c.tick(s, 50) == Action::stop);
  assert(c.view(s) == ViewState::stopping);
  assert(c.tick(s, 60) == Action::none);
  s.busy = s.active = s.muted = false;
  assert(c.tick(s, 70) == Action::none);
  assert(c.view(s) == ViewState::offline);
  s.network = true;
  assert(c.toggle(s, 100) == Action::start);
  c.start_failed();
  assert(c.view(s) == ViewState::error);
  assert(c.tick(s, 101) == Action::none);
  assert(c.toggle(s, 200) == Action::start);
  assert(c.toggle(s, 201) == Action::stop); // explicit cancel before busy
  assert(c.toggle(s, 202) == Action::none);
  assert(c.tick(s, 203) == Action::none);
  assert(c.toggle(s, 1000) == Action::start);
  s.busy = s.active = true;
  assert(c.tick(s, 1001) == Action::none);
  assert(c.tick(s, 121000) == Action::stop);
  assert(c.tick(s, 121001) == Action::none);
  s.busy = s.active = false;
  c.tick(s, 121002);
  assert(c.toggle(s, 122000) == Action::start);
  assert(c.tick(s, 132001) == Action::stop); // start never acknowledged
  assert(c.tick(s, 132002) == Action::none);
  assert(c.toggle(s, 133000) == Action::start);
  s.busy = true;
  assert(c.tick(s, 133001) == Action::none);
  s.busy = false;
  assert(c.tick(s, 133002) == Action::none);
  assert(c.view(s) == ViewState::error); // provider failed before active
  assert(c.toggle(s, 134000) == Action::start);
  s.busy = true;
  assert(c.tick(s, 134001) == Action::none);
  assert(c.tick(s, 144000) == Action::stop); // even if SDK reports busy forever

}
