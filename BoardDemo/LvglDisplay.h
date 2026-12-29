#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <lvgl.h>

// Connects LVGL 9 to an Arduino_GFX display. The ESP32-C3 has no PSRAM, so LVGL renders one tenth of the screen at a time.
namespace LvglDisplay {
  constexpr int width = 240;
  constexpr int height = 240;
  constexpr int bufferLines = height / 10;

  inline uint32_t tick() {
    return millis();
  }

  inline void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
    Arduino_GFX *gfx = static_cast<Arduino_GFX *>(lv_display_get_user_data(display));
    gfx->draw16bitRGBBitmap(area->x1, area->y1, reinterpret_cast<uint16_t *>(pixels), lv_area_get_width(area), lv_area_get_height(area));
    lv_display_flush_ready(display);
  }

  inline bool begin(Arduino_GFX &gfx) {
    alignas(4) static uint8_t buffer[width * bufferLines * sizeof(uint16_t)];
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(width, height);
    if (display == nullptr) {
      return false;
    }
    lv_display_set_user_data(display, &gfx);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, buffer, nullptr, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
    return true;
  }
}
