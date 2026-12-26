// SPDX-License-Identifier: Apache-2.0
#include "Board.hpp"
#include "BoardPins.hpp"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_lcd_gc9a01.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include <cstring>

LV_FONT_DECLARE(live_font_16);
LV_FONT_DECLARE(live_font_22);
namespace board {
namespace {
using namespace spotpear;
constexpr const char *tag = "SpotpearView";
esp_lcd_panel_handle_t panel{};
lv_display_t *display{};
lv_obj_t *status_label{}, *toggle_label{}, *toggle_box{}, *mute_label{};
i2c_master_bus_handle_t touch_bus{};
i2c_master_dev_handle_t touch{};
constexpr size_t rows = 20;
lv_color_t color(uint32_t value) { return lv_color_hex(value); }
uint32_t milliseconds() { return uint32_t(esp_timer_get_time() / 1000); }
bool panel_done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *ctx) {
  lv_display_flush_ready(static_cast<lv_display_t *>(ctx));
  return false;
}
void flush(lv_display_t *d, const lv_area_t *a, uint8_t *pixels) {
  lv_draw_sw_rgb565_swap(pixels, (a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1));
  if (esp_lcd_panel_draw_bitmap(panel, a->x1, a->y1, a->x2 + 1, a->y2 + 1, pixels) != ESP_OK)
    lv_display_flush_ready(d);
}
lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t fg) {
  auto *obj = lv_label_create(parent);
  lv_label_set_text(obj, text);
  lv_obj_set_style_text_font(obj, font, 0);
  lv_obj_set_style_text_color(obj, color(fg), 0);
  return obj;
}
lv_obj_t *box(lv_obj_t *screen, int y, int h, uint32_t bg) {
  auto *obj = lv_obj_create(screen);
  lv_obj_remove_style_all(obj);
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(obj, 124, h);
  lv_obj_set_pos(obj, 58, y);
  lv_obj_set_style_radius(obj, 20, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(obj, color(bg), 0);
  return obj;
}
esp_err_t touch_init() {
  gpio_config_t rst{};
  rst.pin_bit_mask = 1ULL << kTouchReset;
  rst.mode = GPIO_MODE_OUTPUT;
  ESP_RETURN_ON_ERROR(gpio_config(&rst), tag, "touch reset");
  gpio_set_level(gpio_num_t(kTouchReset), 0);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level(gpio_num_t(kTouchReset), 1);
  vTaskDelay(pdMS_TO_TICKS(50));
  i2c_master_bus_config_t cfg{};
  cfg.i2c_port = I2C_NUM_1;
  cfg.sda_io_num = gpio_num_t(kTouchSda);
  cfg.scl_io_num = gpio_num_t(kTouchScl);
  cfg.clk_source = I2C_CLK_SRC_DEFAULT;
  cfg.glitch_ignore_cnt = 7;
  cfg.flags.enable_internal_pullup = true;
  ESP_RETURN_ON_ERROR(i2c_new_master_bus(&cfg, &touch_bus), tag, "touch bus");
  i2c_device_config_t dev{};
  dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  dev.device_address = 0x15;
  dev.scl_speed_hz = 100000;
  return i2c_master_bus_add_device(touch_bus, &dev, &touch);
}
} // namespace

esp_err_t view_init() {
  gpio_config_t bl{};
  bl.pin_bit_mask = 1ULL << kDisplayBacklight;
  bl.mode = GPIO_MODE_OUTPUT;
  gpio_set_level(gpio_num_t(kDisplayBacklight), 1);
  ESP_RETURN_ON_ERROR(gpio_config(&bl), tag, "backlight config");
  spi_bus_config_t bus{};
  bus.mosi_io_num = kDisplayMosi;
  bus.miso_io_num = -1;
  bus.sclk_io_num = kDisplayClock;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = kDisplayWidth * rows * sizeof(uint16_t);
  ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO), tag, "SPI bus");
  lv_init();
  lv_tick_set_cb(milliseconds);
  display = lv_display_create(kDisplayWidth, kDisplayHeight);
  if (!display) return ESP_ERR_NO_MEM;
  lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
  auto *buf = heap_caps_malloc(bus.max_transfer_sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!buf) return ESP_ERR_NO_MEM;
  lv_display_set_buffers(display, buf, nullptr, bus.max_transfer_sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush);
  esp_lcd_panel_io_handle_t io{};
  esp_lcd_panel_io_spi_config_t io_cfg{};
  io_cfg.cs_gpio_num = kDisplayCs;
  io_cfg.dc_gpio_num = kDisplayDc;
  io_cfg.spi_mode = 0;
  io_cfg.pclk_hz = kDisplaySpiHz;
  io_cfg.trans_queue_depth = 2;
  io_cfg.lcd_cmd_bits = 8;
  io_cfg.lcd_param_bits = 8;
  io_cfg.on_color_trans_done = panel_done;
  io_cfg.user_ctx = display;
  ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &io_cfg, &io), tag, "LCD IO");
  esp_lcd_panel_dev_config_t cfg{};
  cfg.reset_gpio_num = kDisplayReset;
  cfg.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
  cfg.bits_per_pixel = 16;
  ESP_RETURN_ON_ERROR(esp_lcd_new_panel_gc9a01(io, &cfg, &panel), tag, "LCD panel");
  ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel), tag, "LCD reset");
  ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel), tag, "LCD init");
  ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(panel, true), tag, "LCD invert");
  ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(panel, true, false), tag, "LCD mirror");
  ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel, true), tag, "LCD enable");
  auto *screen = lv_screen_active();
  lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(screen, color(0x0c1422), 0);
  auto *title = label(screen, "Spotpear OS 2.0", &live_font_22, 0xe6ebf1);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 41);
  status_label = label(screen, "Iniciando", &live_font_16, 0xa7b5ca);
  lv_obj_align(status_label, LV_ALIGN_TOP_MID, 0, 72);
  toggle_box = box(screen, 96, 48, 0x22415d);
  toggle_label = label(toggle_box, "Iniciar", &live_font_22, 0xffffff);
  lv_obj_center(toggle_label);
  auto *mute_box = box(screen, 160, 40, 0x293346);
  mute_label = label(mute_box, "Mudo", &live_font_16, 0xffffff);
  lv_obj_center(mute_label);
  gpio_set_level(gpio_num_t(kDisplayBacklight), 0);
  const auto err = touch_init();
  if (err != ESP_OK) ESP_LOGW(tag, "Touch unavailable: %s", esp_err_to_name(err));
  return ESP_OK;
}
spotpear::TouchSample touch_sample() {
  if (!touch) return {};
  uint8_t reg = 0x02, bytes[5]{};
  if (i2c_master_transmit_receive(touch, &reg, 1, bytes, sizeof(bytes), 20) != ESP_OK) return {};
  return parse_touch(bytes, sizeof(bytes));
}
void view_render(spotpear::ViewState s, bool configured, bool diagnostics) {
  if (!status_label) return;
  const char *status = "Sem Wi-Fi";
  const char *toggle = "Iniciar";
  const char *mute = "Mudo";
  uint32_t bg = 0x293346;
  switch (s) {
  case ViewState::ready: status = "Pronto"; bg = 0x226461; break;
  case ViewState::connecting: status = "Conectando"; toggle = "Cancelar"; bg = 0x855c23; break;
  case ViewState::active: status = "Ao vivo"; toggle = "Parar"; bg = 0x933c42; break;
  case ViewState::muted: status = "Microfone mudo"; toggle = "Parar"; mute = "Reativar mic"; bg = 0x933c42; break;
  case ViewState::stopping: status = "Encerrando"; toggle = "Aguarde"; break;
  case ViewState::error: status = "Falha ao iniciar"; break;
  case ViewState::unconfigured: status = diagnostics ? "Diagnóstico Wi-Fi" : "Configuração pendente"; break;
  case ViewState::offline: if (!configured) status = "Configuração pendente"; break;
  }
  lv_label_set_text(status_label, status);
  lv_label_set_text(toggle_label, toggle);
  lv_label_set_text(mute_label, mute);
  lv_obj_set_style_bg_color(toggle_box, color(bg), 0);
}
void view_tick() { if (display && panel) lv_timer_handler(); }
esp_err_t view_capture(uint8_t *out, size_t capacity) {
  constexpr size_t row_bytes = kDisplayWidth * 2;
  if (!display || !panel || !out || capacity != row_bytes * kDisplayHeight) return ESP_ERR_INVALID_STATE;
  lv_obj_update_layout(lv_screen_active());
  auto *shot = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
  if (!shot) return ESP_ERR_NO_MEM;
  const bool valid = shot->header.w == kDisplayWidth && shot->header.h == kDisplayHeight && shot->header.stride >= row_bytes;
  if (valid) for (size_t y = 0; y < kDisplayHeight; ++y) memcpy(out + y * row_bytes, shot->data + y * shot->header.stride, row_bytes);
  lv_draw_buf_destroy(shot);
  return valid ? ESP_OK : ESP_FAIL;
}
} // namespace board
