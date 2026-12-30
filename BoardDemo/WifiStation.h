#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <esp_wifi.h>
#include <time.h>

// Wi-Fi station with network time, plus a network scan. No call waits for the network; the Wi-Fi stack connects and retries in the background.
class WifiStation {
public:
  enum class State: uint8_t {
    Off,
    Connecting,
    Connected,
    NetworkNotFound,
    Failed
  };

  static constexpr int maxNetworks = 20;

  struct ScannedNetwork {
    String name;
    int signal = 0;
  };

  // Call before anything else uses Wi-Fi. The stack then keeps credentials in memory only, so flash holds just the copy that Settings saves. The time zone is a POSIX TZ string.
  void begin(const char *timeZone) {
    timeZone_ = timeZone;
    WiFi.persistent(false);
    WiFi.onEvent([this](arduino_event_id_t, arduino_event_info_t info) {
      // Leaving on purpose is not a failure.
      if (info.wifi_sta_disconnected.reason != WIFI_REASON_ASSOC_LEAVE) {
        reason_ = info.wifi_sta_disconnected.reason;
      }
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }

  bool connect(const char *ssid, const char *password) {
    // Connecting aborts a scan in progress and can then fail, so stop the scan first.
    if (scanCount_ == WIFI_SCAN_RUNNING) {
      esp_wifi_scan_stop();
      scanCount_ = WIFI_SCAN_FAILED;
    }
    stop();
    ssid_ = ssid;
    reason_ = 0;
    WiFi.setAutoReconnect(true);
    started_ = true;
    // begin() returns the current status, which may still be a failure from an earlier attempt.
    bool failedBefore = WiFi.status() == WL_CONNECT_FAILED;
    startFailed_ = WiFi.begin(ssid, password) == WL_CONNECT_FAILED && !failedBefore;
    configTzTime(timeZone_, "pool.ntp.org", "time.nist.gov");
    return !startFailed_;
  }

  // Disconnects, stops retrying and drops the credentials held in memory.
  void stop() {
    started_ = false;
    if ((WiFi.getMode() & WIFI_MODE_STA) != 0) {
      WiFi.setAutoReconnect(false);
      WiFi.disconnect(false, true);
    }
  }

  State state() const {
    if (!started_) {
      return State::Off;
    }
    if (startFailed_) {
      return State::Failed;
    }
    switch (WiFi.status()) {
      case WL_CONNECTED:
        return State::Connected;
      case WL_NO_SSID_AVAIL:
        return State::NetworkNotFound;
      case WL_CONNECT_FAILED:
        return State::Failed;
      default:
        return State::Connecting;
    }
  }

  // Also checks the network name, so that a status left over from an earlier connection does not count.
  bool connectedTo(const String &ssid) const {
    return state() == State::Connected && WiFi.SSID() == ssid;
  }

  // Network name last passed to connect().
  const String &ssid() const {
    return ssid_;
  }

  // Why the last attempt failed, or an empty string if none has failed since connect().
  const char *lastProblem() const {
    return reason_ == 0 ? "" : failureText();
  }

  // Explains a failed attempt, from the last disconnect reason.
  const char *failureText() const {
    switch (reason_.load()) {
      case WIFI_REASON_AUTH_EXPIRE:
      case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
      case WIFI_REASON_AUTH_FAIL:
      case WIFI_REASON_HANDSHAKE_TIMEOUT:
        return "Check the password";
      case WIFI_REASON_NO_AP_FOUND:
      case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
      case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
      case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
        return "Network not found";
      default:
        return "Connection failed";
    }
  }

  IPAddress address() const {
    return WiFi.localIP();
  }

  // Received signal strength in dBm.
  int signal() const {
    return WiFi.RSSI();
  }

  // Returns false until network time has set the clock.
  bool localTime(struct tm &time) const {
    return getLocalTime(&time, 0);
  }

  // Starts a scan without waiting; scanResult() reports it. An unfinished connection is stopped first, because scanning fails during one.
  void startScan() {
    if (state() != State::Connected) {
      stop();
    }
    scanCount_ = WIFI_SCAN_RUNNING;
    scanStarted_ = false;
    scanRequestedAt_ = millis();
  }

  // WIFI_SCAN_RUNNING while scanning, WIFI_SCAN_FAILED after a failure, otherwise the number of networks. Call until it is no longer running.
  int scanResult() {
    if (scanCount_ != WIFI_SCAN_RUNNING) {
      return scanCount_;
    }
    if (!scanStarted_) {
      // Starting fails for a moment after a connection attempt stops, so try for a few seconds.
      scanStarted_ = WiFi.scanNetworks(true) != WIFI_SCAN_FAILED;
      if (!scanStarted_ && millis() - scanRequestedAt_ >= scanStartTimeoutMs_) {
        scanCount_ = WIFI_SCAN_FAILED;
      }
      return scanCount_;
    }
    int found = WiFi.scanComplete();
    if (found != WIFI_SCAN_RUNNING) {
      scanCount_ = found < 0 ? WIFI_SCAN_FAILED : collect(found);
      WiFi.scanDelete();
    }
    return scanCount_;
  }

  const ScannedNetwork &scanned(int index) const {
    return networks_[index];
  }

private:
  static constexpr uint32_t scanStartTimeoutMs_ = 3000;

  // Lists each name once, with its strongest signal.
  int collect(int found) {
    int count = 0;
    for (int i = 0; i < found; i++) {
      String name = WiFi.SSID(i);
      int signal = WiFi.RSSI(i);
      int same = 0;
      while (same < count && networks_[same].name != name) {
        same++;
      }
      if (name.length() == 0 || same == maxNetworks) {
        continue;
      }
      if (same == count) {
        networks_[count].name = name;
        networks_[count].signal = signal;
        count++;
      } else if (signal > networks_[same].signal) {
        networks_[same].signal = signal;
      }
    }
    return count;
  }

  const char *timeZone_ = "UTC0";
  String ssid_;
  std::atomic<uint8_t> reason_{0};
  ScannedNetwork networks_[maxNetworks];
  int scanCount_ = WIFI_SCAN_FAILED;
  uint32_t scanRequestedAt_ = 0;
  bool scanStarted_ = false;
  bool started_ = false;
  bool startFailed_ = false;
};
