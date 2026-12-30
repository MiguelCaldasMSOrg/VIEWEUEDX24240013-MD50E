#pragma once

#include "WiFi.h"
#include "esp_err.h"

constexpr int ESP_WIFI_MAX_CONN_NUM = 10;

struct wifi_sta_info_t {
  uint8_t mac[6];
};

struct wifi_sta_list_t {
  wifi_sta_info_t sta[ESP_WIFI_MAX_CONN_NUM];
  int num;
};

inline esp_err_t esp_wifi_ap_get_sta_list(wifi_sta_list_t *list) {
  list->num = static_cast<int>(WiFi.joined.size());
  for (int i = 0; i < list->num; i++) {
    list->sta[i] = {};
    list->sta[i].mac[5] = WiFi.joined[i].mac;
  }
  return ESP_OK;
}

inline esp_err_t esp_wifi_scan_stop() {
  WiFi.scanStops++;
  WiFi.scanOutcome = WIFI_SCAN_FAILED;
  return ESP_OK;
}
