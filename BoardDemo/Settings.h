#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <esp_random.h>
#include <nvs_flash.h>
#include "DeviceNames.h"

// Settings kept in flash. The Wi-Fi credentials have their own NVS partition (see partitions.csv), so clearing them can erase every copy.
class Settings {
public:
  static constexpr const char *wifiPartition = "wificreds";

  // Returns false if the credential partition is missing or unusable, for example when built without partitions.csv.
  bool begin() {
    wifiReady_ = openWifiPartition();
    return wifiReady_;
  }

  bool hasWifi() const {
    String ssid;
    String password;
    return loadWifi(ssid, password);
  }

  bool loadWifi(String &ssid, String &password) const {
    Preferences wifi;
    if (!wifiReady_ || !wifi.begin(wifiNamespace_, false, wifiPartition) || !wifi.isKey("ssid")) {
      return false;
    }
    ssid = wifi.getString("ssid");
    password = wifi.getString("password");
    return ssid.length() > 0;
  }

  bool saveWifi(const String &ssid, const String &password) {
    Preferences wifi;
    if (!wifiReady_ || !wifi.begin(wifiNamespace_, false, wifiPartition)) {
      return false;
    }
    wifi.putString("password", password);
    wifi.putString("ssid", ssid);
    // An open network has an empty password, so check by reading back rather than by the number of bytes written.
    return wifi.isKey("password") && wifi.getString("password") == password && wifi.getString("ssid") == ssid;
  }

  // NVS keeps old copies of replaced or removed values, so erase the whole partition.
  bool clearWifi() {
    wifiReady_ = nvs_flash_erase_partition(wifiPartition) == ESP_OK && openWifiPartition();
    return wifiReady_;
  }

  String bluetoothName() const {
    Preferences device;
    if (device.begin(deviceNamespace_) && device.isKey("blename")) {
      return device.getString("blename");
    }
    return DeviceNames::bluetooth;
  }

  bool saveBluetoothName(const String &name) {
    Preferences device;
    return device.begin(deviceNamespace_) && device.putString("blename", name) == name.length();
  }

  // Password of the board's setup access point, generated once so that a phone which saved the network can join it again.
  // Call after the radio is on, so that esp_random() is truly random.
  String accessPointPassword() {
    Preferences device;
    if (device.begin(deviceNamespace_) && device.isKey("appassword")) {
      return device.getString("appassword");
    }
    // Ten characters, without look-alikes such as 0 and o or 1 and l.
    static constexpr char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
    char password[11] = {};
    for (int i = 0; i < 10; i++) {
      password[i] = alphabet[esp_random() % (sizeof(alphabet) - 1)];
    }
    device.putString("appassword", password);
    return password;
  }

private:
  static constexpr const char *wifiNamespace_ = "wifi";
  static constexpr const char *deviceNamespace_ = "demo";

  static bool openWifiPartition() {
    esp_err_t result = nvs_flash_init_partition(wifiPartition);
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      if (nvs_flash_erase_partition(wifiPartition) != ESP_OK) {
        return false;
      }
      result = nvs_flash_init_partition(wifiPartition);
    }
    return result == ESP_OK;
  }

  bool wifiReady_ = false;
};
