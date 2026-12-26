// SPDX-License-Identifier: Apache-2.0
#include "AudioFormat.hpp"
#include "Board.hpp"
#include "BoardPins.hpp"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <atomic>

namespace board {
namespace {
using namespace spotpear;
constexpr size_t chunk = kAudioFrameSamples;
constexpr gpio_num_t amp = gpio_num_t(kAmpEnable);
i2s_chan_handle_t tx{}, rx{};
i2c_master_bus_handle_t codec_bus{};
esp_codec_dev_handle_t codec{};
std::atomic<bool> opened{false};
uint32_t starvations{};
portMUX_TYPE counter_lock = portMUX_INITIALIZER_UNLOCKED;
bool IRAM_ATTR tx_empty(i2s_chan_handle_t, i2s_event_data_t *, void *) {
  portENTER_CRITICAL_ISR(&counter_lock);
  ++starvations;
  portEXIT_CRITICAL_ISR(&counter_lock);
  return false;
}
void amplifier_off() { gpio_set_level(amp, 0); }
} // namespace

esp_err_t audio_hold_off() {
  // PA is held off even with an unconfigured offline firmware.
  gpio_config_t pin{};
  pin.pin_bit_mask = 1ULL << kAmpEnable;
  pin.mode = GPIO_MODE_OUTPUT;
  ESP_RETURN_ON_ERROR(gpio_set_level(amp, 0), "SpotpearAudio", "PA latch");
  ESP_RETURN_ON_ERROR(gpio_config(&pin), "SpotpearAudio", "PA config");
  return gpio_set_level(amp, 0);
}

esp_err_t audio_init() {
  ESP_RETURN_ON_ERROR(audio_hold_off(), "SpotpearAudio", "PA hold off");
  i2c_master_bus_config_t bus{};
  bus.i2c_port = I2C_NUM_0;
  bus.sda_io_num = gpio_num_t(kCodecSda);
  bus.scl_io_num = gpio_num_t(kCodecScl);
  bus.clk_source = I2C_CLK_SRC_DEFAULT;
  bus.glitch_ignore_cnt = 7;
  bus.flags.enable_internal_pullup = true;
  ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus, &codec_bus), "SpotpearAudio", "codec I2C");
  // Single ES8311 codec owns simultaneous RX and TX on one I2S controller.
  i2s_chan_config_t channels = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channels.dma_desc_num = 6;
  channels.dma_frame_num = chunk;
  channels.auto_clear = true;
  ESP_RETURN_ON_ERROR(i2s_new_channel(&channels, &tx, &rx), "SpotpearAudio", "I2S channels");
  i2s_std_config_t format{};
  format.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(kAudioSampleRate);
  format.slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  format.gpio_cfg.mclk = gpio_num_t(kAudioMclk);
  format.gpio_cfg.bclk = gpio_num_t(kAudioBclk);
  format.gpio_cfg.ws = gpio_num_t(kAudioWs);
  format.gpio_cfg.dout = gpio_num_t(kAudioTx);
  format.gpio_cfg.din = gpio_num_t(kAudioRx);
  ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(tx, &format), "SpotpearAudio", "TX init");
  ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(rx, &format), "SpotpearAudio", "RX init");
  i2s_event_callbacks_t callbacks{};
  callbacks.on_send_q_ovf = tx_empty;
  ESP_RETURN_ON_ERROR(i2s_channel_register_event_callback(tx, &callbacks, nullptr), "SpotpearAudio", "DMA counter");
  audio_codec_i2s_cfg_t data_cfg{};
  data_cfg.port = I2S_NUM_0;
  data_cfg.tx_handle = tx;
  data_cfg.rx_handle = rx;
  const auto *data = audio_codec_new_i2s_data(&data_cfg);
  audio_codec_i2c_cfg_t ctrl_cfg{};
  ctrl_cfg.port = I2C_NUM_0;
  ctrl_cfg.addr = ES8311_CODEC_DEFAULT_ADDR;
  ctrl_cfg.bus_handle = codec_bus;
  const auto *ctrl = audio_codec_new_i2c_ctrl(&ctrl_cfg);
  const auto *gpio = audio_codec_new_gpio();
  if (!data || !ctrl || !gpio) return ESP_ERR_NO_MEM;
  es8311_codec_cfg_t cfg{};
  cfg.ctrl_if = ctrl;
  cfg.gpio_if = gpio;
  cfg.codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH;
  cfg.pa_pin = GPIO_NUM_NC; // explicitly managed above; no automatic PA enable
  cfg.use_mclk = true;
  const auto *device = es8311_codec_new(&cfg);
  if (!device) return ESP_FAIL;
  esp_codec_dev_cfg_t dev{};
  dev.dev_type = ESP_CODEC_DEV_TYPE_IN_OUT;
  dev.codec_if = device;
  dev.data_if = data;
  codec = esp_codec_dev_new(&dev);
  return codec ? ESP_OK : ESP_FAIL;
}

esp_err_t audio_open(void *) {
  if (!codec || opened.load()) return ESP_ERR_INVALID_STATE;
  amplifier_off();
  esp_codec_dev_sample_info_t f{};
  f.sample_rate = kAudioSampleRate;
  f.bits_per_sample = 16;
  f.channel = 2; // paired I2S slots; microphone selects left, output duplicates mono
  if (esp_codec_dev_open(codec, &f) != 0 ||
      esp_codec_dev_set_out_vol(codec, 20) != 0 ||
      esp_codec_dev_set_in_gain(codec, 18) != 0) {
    esp_codec_dev_close(codec);
    amplifier_off();
    return ESP_FAIL;
  }
  if (gpio_set_level(amp, 1) != ESP_OK) {
    esp_codec_dev_close(codec);
    amplifier_off();
    return ESP_FAIL;
  }
  opened = true;
  return ESP_OK;
}
void audio_close(void *) {
  amplifier_off();
  if (opened.exchange(false)) esp_codec_dev_close(codec);
}
esp_err_t audio_read(void *, int16_t *pcm, size_t samples) {
  if (!opened || !pcm || !samples || samples > chunk) return ESP_ERR_INVALID_STATE;
  int16_t stereo[chunk * 2];
  size_t received = 0;
  const size_t bytes = samples * 2 * sizeof(int16_t);
  auto result = i2s_channel_read(rx, stereo, bytes, &received, 250);
  if (result != ESP_OK || received != bytes) return result == ESP_OK ? ESP_FAIL : result;
  pick_left(stereo, pcm, samples);
  return ESP_OK;
}
esp_err_t audio_write(void *, const int16_t *pcm, size_t samples) {
  if (!opened || !pcm) return ESP_ERR_INVALID_STATE;
  int16_t stereo[chunk * 2];
  const int64_t deadline = esp_timer_get_time() + 500000;
  while (samples) {
    const size_t n = std::min(samples, chunk);
    duplicate_mono(pcm, stereo, n);
    const int64_t remaining = (deadline - esp_timer_get_time()) / 1000;
    if (!opened || remaining <= 0) return ESP_ERR_TIMEOUT;
    size_t written = 0;
    const size_t bytes = n * 2 * sizeof(int16_t);
    auto result = i2s_channel_write(tx, stereo, bytes, &written, remaining);
    if (result != ESP_OK || written != bytes) return result == ESP_OK ? ESP_FAIL : result;
    pcm += n;
    samples -= n;
  }
  return ESP_OK;
}
uint32_t audio_starvations(void *) {
  portENTER_CRITICAL(&counter_lock);
  uint32_t value = starvations;
  portEXIT_CRITICAL(&counter_lock);
  return value;
}
} // namespace board
