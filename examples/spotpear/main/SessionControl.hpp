// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>

namespace spotpear {
enum class Action { none, start, stop, mute, unmute };
enum class ViewState { offline, unconfigured, ready, connecting, active, muted, stopping, error };
struct Snapshot {
  bool network{}, configured{}, busy{}, active{}, muted{}, finalized{};
};
class SessionControl {
public:
  static constexpr uint32_t kMaxSessionMs = 120000;
  static constexpr uint32_t kStartTimeoutMs = 10000;
  Action toggle(const Snapshot &s, uint32_t now) {
    if (stopping_) return Action::none;
    if (requested_ || s.busy || s.active) return stop();
    if (!s.configured || !s.network) return Action::none;
    requested_ = true;
    observed_ = became_active_ = false;
    error_ = false;
    started_ = now;
    return Action::start;
  }
  Action tick(const Snapshot &s, uint32_t now) {
    if (stopping_) {
      if (!s.busy && !s.active) reset();
      return Action::none;
    }
    if (s.busy || s.active) observed_ = true;
    if (s.active) became_active_ = true;
    if (requested_ && observed_ && !s.busy && !s.active) {
      error_ = !became_active_ || !s.finalized;
      reset();
      return Action::none;
    }
    if (requested_ && (!s.network || uint32_t(now - started_) >= kMaxSessionMs ||
                       (!became_active_ && uint32_t(now - started_) >= kStartTimeoutMs))) {
      error_ = !s.network || !became_active_;
      return stop();
    }
    return Action::none;
  }
  Action mute(const Snapshot &s) const {
    if (!s.active || stopping_) return Action::none;
    return s.muted ? Action::unmute : Action::mute;
  }
  void start_failed() { reset(); error_ = true; }
  ViewState view(const Snapshot &s) const {
    if (stopping_) return ViewState::stopping;
    if (s.active) return s.muted ? ViewState::muted : ViewState::active;
    if (requested_ || s.busy) return ViewState::connecting;
    if (!s.configured) return s.network ? ViewState::unconfigured : ViewState::offline;
    if (!s.network) return ViewState::offline;
    return error_ ? ViewState::error : ViewState::ready;
  }
private:
  Action stop() { stopping_ = true; return Action::stop; }
  void reset() { requested_ = observed_ = became_active_ = stopping_ = false; }
  bool requested_{}, observed_{}, became_active_{}, stopping_{}, error_{};
  uint32_t started_{};
};
} // namespace spotpear
