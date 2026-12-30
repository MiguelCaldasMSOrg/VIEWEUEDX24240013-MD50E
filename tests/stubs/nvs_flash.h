#pragma once

#include <vector>
#include "Preferences.h"
#include "esp_err.h"

constexpr esp_err_t ESP_ERR_NVS_NO_FREE_PAGES = 0x110d;
constexpr esp_err_t ESP_ERR_NVS_NEW_VERSION_FOUND = 0x1110;

// Results of the next partition initializations, first one first; ESP_OK once empty.
inline std::vector<esp_err_t> fakeNvsInitResults;
inline int fakeNvsErases = 0;

inline esp_err_t nvs_flash_init_partition(const char *) {
  if (fakeNvsInitResults.empty()) {
    return ESP_OK;
  }
  esp_err_t result = fakeNvsInitResults.front();
  fakeNvsInitResults.erase(fakeNvsInitResults.begin());
  return result;
}

inline esp_err_t nvs_flash_erase_partition(const char *partition) {
  fakeNvsErases++;
  fakeNvs.erase(partition);
  return ESP_OK;
}
