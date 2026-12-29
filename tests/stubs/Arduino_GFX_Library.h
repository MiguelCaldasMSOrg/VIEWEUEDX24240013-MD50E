#pragma once

#include <cstdint>

constexpr int GFX_NOT_DEFINED = -1;
extern bool displayBeginSucceeds;
// RGB565 pixels as the panel would show them.
extern uint16_t framebuffer[240 * 240];

class Arduino_ESP32SPI {
public:
  Arduino_ESP32SPI(int, int, int, int, int) {
  }
};

class Arduino_GFX {
public:
  void fillScreen(uint16_t color) {
    for (uint16_t &pixel: framebuffer) {
      pixel = color;
    }
  }

  void draw16bitRGBBitmap(int16_t x, int16_t y, uint16_t *bitmap, int16_t width, int16_t height) {
    for (int row = 0; row < height; row++) {
      for (int column = 0; column < width; column++) {
        framebuffer[(y + row) * 240 + x + column] = bitmap[row * width + column];
      }
    }
  }
};

class Arduino_GC9A01: public Arduino_GFX {
public:
  Arduino_GC9A01(Arduino_ESP32SPI *, int, int, bool) {
  }

  bool begin(int) {
    return displayBeginSucceeds;
  }
};
