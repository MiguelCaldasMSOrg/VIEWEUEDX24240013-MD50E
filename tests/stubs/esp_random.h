#pragma once

#include <cstdint>

// A repeatable sequence in place of the hardware random number generator.
inline uint32_t esp_random() {
  static uint32_t state = 1;
  state = state * 1103515245 + 12345;
  return state >> 8;
}
