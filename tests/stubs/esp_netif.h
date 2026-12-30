#pragma once

#include "WiFi.h"
#include "esp_err.h"

struct esp_netif_pair_mac_ip_t {
  uint8_t mac[6];
  struct {
    uint32_t addr;
  } ip;
};

// The access point's DHCP leases for the listed devices, 0.0.0.0 for unknown ones.
inline esp_err_t esp_netif_dhcps_get_clients_by_mac(esp_netif_t *, int count, esp_netif_pair_mac_ip_t *pairs) {
  for (int i = 0; i < count; i++) {
    pairs[i].ip.addr = 0;
    for (const FakeStation &station: WiFi.joined) {
      if (station.mac == pairs[i].mac[5]) {
        pairs[i].ip.addr = station.lease.value;
      }
    }
  }
  return ESP_OK;
}
