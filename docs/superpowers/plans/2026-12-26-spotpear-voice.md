# Spotpear Live Voice Implementation Plan

> For agentic workers: use the superpowers executing-plans or subagent-driven-development workflow task-by-task; verify each change before continuing.

**Goal:** A new board example for Live voice on Spotpear 1.28-inch BOX.

**Architecture:** Keep protocol, WebRTC, and Opus in the upstream components. Implement dedicated board adapters and a standalone UI. Use the public hardware mapping as the initial contract, not a substitute for physical tests.

**Tech stack:** ESP-IDF 5.5.6, ESP32-S3, C/C++, upstream Live SDK, ES8311, ESP LCD and LVGL where compatible.

**Spec:** `docs/superpowers/specs/2026-12-26-spotpear-voice-design.md`.

## Global constraints

No private credentials, firmware binaries, old project internals or customer data in the public branch. No changes to upstream examples or Live components without evidence. No automatic audio capture, real requests in CI, NVS erase or device flash in this phase.

## Review focus

- Wrong board revision/pin direction: no hardware write until mapping verified.
- Shared I2S ADC/DAC and failure cleanup: microphone and amplifier off on failure.
- Double Start and Wi-Fi loss: one session, bounded close, predictable idle UI.
- Missing credentials and unavailable voice model: no repeated calls; explicit error.
- Partition mismatch or oversized image: build may pass, installation must remain blocked.

### Task 1 — Baseline and board contract

- [x] Fork upstream and create a separate branch from `4d7aacd963479d09f14b685946e8e4d0c42b8fa2`.
- [x] Run upstream host C/C++ and Python suites. Use cJSON pinned in ESP-IDF 5.5.6 (`b2890c8d76bbb64e710585ebc0a917196b9c67e7`) for the host build.
- [x] Add `tests/test_spotpear_board.cpp`, register CTest target `spotpear_board`, verify initially missing header; implement the public mapping in `examples/spotpear/main/BoardPins.hpp` and verify no role collisions.
- [x] Re-run all 26 CTest targets; ASan/UBSan compiled in, leak detection disabled for this run only because LeakSanitizer fails under ptrace in this environment. Python suite: 93 tests ran successfully using pinned `tools/cinema-requirements.txt`.

### Task 2 — Standalone application / build

Files: `examples/spotpear/{CMakeLists.txt,sdkconfig.defaults,README.md}`, `examples/spotpear/main/{CMakeLists.txt,idf_component.yml,main.cpp}`, `tools/prepare_spotpear.py` (only if a distinct preparation script is needed). Follow `examples/sonatino` for minimal startup and `examples/waveshare_round` for the component and UI layout. Confirm dependency versions and license notices; use the shared preparation tooling and an external private cache. Configure N16R8 and keep device provisioning separate. Add a compile-only fixture with synthetic credentials. Verify `idf.py -C examples/spotpear set-target esp32s3 build` in a clean pinned environment, record ELF/image sizes, and compare the intended partition table before any install. No default demo partition assumptions.

### Task 3 — Audio path / physical gating

Files: `examples/spotpear/main/Audio.cpp`, `AudioFormat.hpp`, `Board.hpp`, `tests/test_spotpear_audio.cpp`. Implement the `live_esp32_config_t` board callbacks: `esp_err_t audio_open(void*)`, `void audio_close(void*)`, `esp_err_t audio_read(void*, int16_t*, size_t)`, `esp_err_t audio_write(void*, const int16_t*, size_t)`; confirm exact callback declarations against the pinned header. Host-test signed extrema, frame boundaries, channel conversion if codec requires it, repeated open/close and failed initialization. Keep PA safe and avoid allocating channels on every session. After build, physical offline test recording/playback with no remote endpoint; measure levels and clipping at conservative volume, verify absence of stuck microphone or output.

### Task 4 — Touch / screen / session control

Files: `examples/spotpear/main/View.cpp`, `SessionControl.hpp`, `tests/test_spotpear_session.cpp`. Unit-test state transitions on ready, start, connection failure, stop, disconnect, mute, duplicate clicks and missing credentials. Use `live_esp32_start`, `live_esp32_stop`, `live_esp32_mute`, `live_esp32_status`; only start with network and explicit user action. Close immediately on stop/loss. Report captions and status without exposing keys or logs. Confirm offline display and touch orientation on the real board first.

### Task 5 — Integration and acceptance

Run complete host suite, board build and opt-in hardware offline tests. With separate approval and a configured model/account, verify a short Portuguese Live call, mute, interruption, Stop, reconnect and usage (no automatic retries, background capture or external actions). Record SHA, board revision, toolchain, image size, measured RAM, test outcomes, session duration and failure reasons without transcripts or secrets. Design safe persistence/rollback separately, and obtain approval before touching existing firmware. Do not claim hardware voice works from the host tests alone.
