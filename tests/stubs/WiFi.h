#pragma once

#include <cstdint>
#include <functional>
#include <vector>
#include "Arduino.h"

enum wifi_mode_t {
  WIFI_MODE_NULL = 0,
  WIFI_MODE_STA = 1,
  WIFI_MODE_AP = 2,
  WIFI_MODE_APSTA = 3
};

constexpr wifi_mode_t WIFI_AP_STA = WIFI_MODE_APSTA;

enum wl_status_t {
  WL_IDLE_STATUS = 0,
  WL_NO_SSID_AVAIL = 1,
  WL_CONNECTED = 3,
  WL_CONNECT_FAILED = 4,
  WL_CONNECTION_LOST = 5,
  WL_DISCONNECTED = 6
};

constexpr int16_t WIFI_SCAN_RUNNING = -1;
constexpr int16_t WIFI_SCAN_FAILED = -2;

enum wifi_err_reason_t {
  WIFI_REASON_AUTH_EXPIRE = 2,
  WIFI_REASON_ASSOC_LEAVE = 8,
  WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT = 15,
  WIFI_REASON_NO_AP_FOUND = 201,
  WIFI_REASON_AUTH_FAIL = 202,
  WIFI_REASON_HANDSHAKE_TIMEOUT = 204,
  WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY = 210,
  WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD = 211,
  WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD = 212
};

enum arduino_event_id_t {
  ARDUINO_EVENT_WIFI_STA_DISCONNECTED
};

struct arduino_event_info_t {
  struct {
    uint8_t reason;
  } wifi_sta_disconnected;
};

struct IPAddress {
  // Network byte order, as in lwIP.
  uint32_t value = 0;

  IPAddress() = default;

  IPAddress(uint32_t address): value(address) {
  }

  IPAddress(uint8_t first, uint8_t second, uint8_t third, uint8_t fourth): value(first | second << 8 | third << 16 | static_cast<uint32_t>(fourth) << 24) {
  }

  bool operator==(const IPAddress &other) const {
    return value == other.value;
  }

  bool operator!=(const IPAddress &other) const {
    return value != other.value;
  }

  String toString() const {
    char text[16] = "";
    snprintf(text, sizeof(text), "%u.%u.%u.%u", value & 255, value >> 8 & 255, value >> 16 & 255, value >> 24);
    return text;
  }
};

struct FakeNetwork {
  String name;
  int signal;
};

// A device joined to the access point, with its DHCP lease.
struct FakeStation {
  uint8_t mac;
  IPAddress lease;
};

struct esp_netif_t {
};

struct FakeAccessPointInterface {
  esp_netif_t *netif() {
    static esp_netif_t interface;
    return &interface;
  }
};

struct FakeWiFi {
  wifi_mode_t currentMode = WIFI_MODE_NULL;
  bool persistentValue = true;
  bool persistentAtStart = true;
  bool autoReconnect = true;
  wl_status_t statusValue = WL_DISCONNECTED;
  int beginCount = 0;
  // Credentials the station currently holds.
  String ssid;
  String password;
  bool apOpen = false;
  String apName;
  String apPassword;
  int scanStartFailures = 0;
  int scanStarts = 0;
  int scanStops = 0;
  int16_t scanOutcome = WIFI_SCAN_RUNNING;
  std::vector<FakeNetwork> networks;
  std::vector<FakeStation> joined;
  FakeAccessPointInterface AP;
  std::function<void(arduino_event_id_t, arduino_event_info_t)> disconnected;

  void persistent(bool enable) {
    persistentValue = enable;
  }

  void onEvent(std::function<void(arduino_event_id_t, arduino_event_info_t)> callback, arduino_event_id_t) {
    disconnected = callback;
  }

  wifi_mode_t getMode() {
    return currentMode;
  }

  bool mode(wifi_mode_t newMode) {
    if (currentMode == WIFI_MODE_NULL) {
      persistentAtStart = persistentValue;
    }
    currentMode = newMode;
    return true;
  }

  void addMode(wifi_mode_t added) {
    mode(static_cast<wifi_mode_t>(currentMode | added));
  }

  // A disconnect event, as the stack reports it.
  void report(uint8_t reason) {
    arduino_event_info_t info = {};
    info.wifi_sta_disconnected.reason = reason;
    disconnected(ARDUINO_EVENT_WIFI_STA_DISCONNECTED, info);
  }

  wl_status_t begin(const char *name, const char *passphrase) {
    addMode(WIFI_MODE_STA);
    beginCount++;
    ssid = name;
    password = passphrase;
    // Like the core, report the status left over until events change it.
    return statusValue;
  }

  bool disconnect(bool, bool eraseap) {
    // A station that gave up is idle, so disconnecting it reports nothing and leaves its status.
    if (statusValue != WL_CONNECT_FAILED) {
      statusValue = WL_DISCONNECTED;
      report(WIFI_REASON_ASSOC_LEAVE);
    }
    if (eraseap) {
      ssid = "";
      password = "";
    }
    return true;
  }

  void setAutoReconnect(bool enable) {
    autoReconnect = enable;
  }

  wl_status_t status() {
    return statusValue;
  }

  String SSID() {
    return statusValue == WL_CONNECTED ? ssid : String();
  }

  IPAddress localIP() {
    // An address reserved for documentation.
    return {192, 0, 2, 7};
  }

  int RSSI() {
    return -56;
  }

  bool softAP(const char *name, const char *passphrase) {
    addMode(WIFI_MODE_AP);
    apOpen = true;
    apName = name;
    apPassword = passphrase;
    return true;
  }

  bool softAPdisconnect(bool) {
    apOpen = false;
    mode(static_cast<wifi_mode_t>(currentMode & ~WIFI_MODE_AP));
    return true;
  }

  IPAddress softAPIP() {
    return {192, 168, 4, 1};
  }

  int16_t scanNetworks(bool) {
    if (scanStartFailures > 0) {
      scanStartFailures--;
      return WIFI_SCAN_FAILED;
    }
    addMode(WIFI_MODE_STA);
    scanStarts++;
    scanOutcome = WIFI_SCAN_RUNNING;
    return WIFI_SCAN_RUNNING;
  }

  int16_t scanComplete() {
    return scanOutcome;
  }

  void scanDelete() {
  }

  String SSID(uint8_t index) {
    return networks[index].name;
  }

  int RSSI(uint8_t index) {
    return networks[index].signal;
  }
};

inline FakeWiFi WiFi;
