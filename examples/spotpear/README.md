# Spotpear OS 2.0 — experimental Live voice firmware

Target: Spotpear ESP32-S3 N16R8 1.28-inch BOX, 240×240 GC9A01 display and CST816-family touch, ES8311 duplex audio. This is **not** a Waveshare firmware or an image suitable for flashing an existing board. The first implementation uses explicit touch Start/Stop, mute, an offline state and a two-minute maximum per session. No camera, tools or background microphone streaming. It uses the upstream SDK for Live signaling/audio transport; it does not implement an operating system kernel or carry ChatGPT history.

## Build only (no credentials)

Use ESP-IDF 5.5.6 for ESP32-S3 and its Python environment, with `idf-component-manager==2.5.2` as in upstream CI. From the repository root:

```sh
python tools/prepare_spotpear.py --offline --cache /tmp/spotpear-build
export LIVE_VOICE_PRIVATE_DIR=/tmp/spotpear-build/private
export LIVE_PEER_DEPS_DIR=/tmp/spotpear-build/vendor/peer
idf.py -C examples/spotpear build
```

`--offline` writes an empty key and network profile. The app consequently does not initialize Wi-Fi or Live. The external cache also contains the upstream pinned transport dependencies. `partitions.csv` is a build-only example; it is **not** a migration map. Compare actual board partitions and verify independently before installing anything. No erase or flash is part of this project increment.

For later real acceptance, use a dedicated private API key and Wi-Fi profile via the same external-cache procedure as the upstream examples (without `--offline`); access to the Live model must be confirmed first. No real credential is needed to compile. Device-side direct signaling is an initial design; the SDK's `exchange_sdp` option can support a separately authenticated provisioning service later without changing the audio transport. The initial implementation intentionally does not enable Responses delegation or web search.

## Controls

- Dark circular screen, centered status, Iniciar / Cancelar / Parar, Mudo / Reativar mic.
- Touch is accepted only after a complete valid press/release inside the same control; failed I2C reads cancel gestures.
- The ESP32 opens the codec only when the SDK starts a session. The amplifier stays off during codec setup and shuts down on close; microphone stereo-left selection is an assumption pending physical confirmation. Physical audio quality, touch orientation, display colors, volume/gain, recovery and flash fit are not proven by host tests.
- Start is ignored while offline or without provisioning. Disconnect stops a session. A two-minute cap prevents indefinite running after a user starts a session. Mute means input transmission through the SDK, not a physical privacy switch.

## Verification

`spotpear_board`, `spotpear_session`, `spotpear_touch` and `spotpear_audio` host targets cover pin roles, state transitions, failed touch reads and integer PCM conversion. `test_prepare_spotpear.py` covers offline config and refusal of credential paths in offline mode. These use synthetic input only. Hardware bring-up and Live API testing remain separate acceptance stages. No firmware images or private provisioning files should be published.

See the [design](../../docs/superpowers/specs/2026-12-26-spotpear-voice-design.md) and [plan](../../docs/superpowers/plans/2026-12-26-spotpear-voice.md).

## Wi-Fi diagnostics

See [remote testing](REMOTE_TESTING.md) for the optional paired HTTPS status and logical screen capture, with diagnostics-only provisioning independent of Live. Wireless OTA and physical acceptance remain separate steps.
