# Spotpear 1.28-inch BOX Live voice port

## Goal

A new standalone ESP32-S3 application based on the Live SDK, for the Spotpear N16R8 1.28-inch round LCD BOX. First prove explicit user-initiated voice conversation in Portuguese with the board microphone and speaker. Existing board firmware is not replaced until hardware acceptance; this branch is a development target, not a flashable release.

## Architecture and alternatives

Use a standalone `examples/spotpear` application, retaining `components/live`, `live_esp32`, and `live_peer` unchanged unless a demonstrated SDK defect requires a separate patch. Reusing a full Waveshare BSP is inappropriate: its display, codec wiring, and touch configuration differ. A local WebSocket Realtime bridge is not the Live session protocol; it is not required for this prototype. A private provisioning/signaling service remains an option to evaluate separately if device-side long-lived key storage is unacceptable. Do not assume an existing account or model grants access to Live.

## Hardware and constraints

- ESP32-S3, 16 MiB flash, 8 MiB PSRAM; GC9A01-class SPI 240×240 LCD, CST816-family touch, ES8311 audio codec. Confirm the exact revision before initialization or flashing.
- `examples/spotpear/main/BoardPins.hpp` records public pin mappings, cross-referenced against the [manufacturer guide](https://spotpear.com/index.php/wiki/ESP32-S3-N16R8-AI-DeepSeek-XiaoZhi-XiaGe-Qwen-DouBao-1.28-inch-Round-LCD-BOX-TouchScreen.html) and [upstream board configuration](https://github.com/78/xiaozhi-esp32/blob/d91d6824309d12df5fc3db5edf8145ee829135d7/main/boards/spotpear/sp-esp32-s3-1.28-box/config.h). Treat these as candidate values, not evidence of physical bring-up.
- Match upstream ESP-IDF 5.5.6 and dependency pins. The audio callback boundary is PCM16 mono 24 kHz; actual codec channel slots and clocking require verification. Keep amplifier disabled during initialization and failures.
- UI: offline-ready, connecting, listening/active, muted, stopping, error. Start/Stop and mute explicit; initially disable speech-wake and background audio. No camera, remote actions, CSI, or persistent history in this increment.
- Keep all API keys, Wi-Fi settings, device-specific provisioned data, logs, generated credentials, firmware and flash images outside the public fork. Use synthetic test fixtures. No live API calls in CI. Begin with conservative session duration and volume; avoid paid backend options unless configured.
- Do not silently erase NVS or assume a demo's factory-partition map is compatible. Read and compare actual flash/partition layout, application size, rollback strategy and recovery material first. No physical writes until an explicit acceptance step.

## Acceptance

Host tests and firmware build in a pinned toolchain, then board-specific offline display/touch and microphone/speaker tests; verified controlled Live session, stop/mute behavior, Wi-Fi loss recovery, memory headroom and cost accounting. Only then consider a supported install and rollback proof. The current host-only pin contract is not a firmware or a hardware validation.
