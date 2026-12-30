#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include "DeviceNames.h"
#include "Settings.h"
#include "WifiStation.h"

// Wi-Fi setup over the board's own access point: a phone or computer joins it, picks or types a network name and sends the password on a web page.
// They are saved only after the board has connected with them. The same page changes the Bluetooth name. Only devices on the access point are answered.
class SetupPortal {
public:
  // Finished means that the board connected, the credentials are saved and the access point is closed.
  enum class State: uint8_t {
    Off,
    Waiting,
    Connecting,
    Failed,
    Connected,
    Finished
  };

  SetupPortal(WifiStation &station, Settings &settings): station_(station), settings_(settings) {}

  // Opens the access point and serves the setup page. Call update() often while it is open.
  bool begin() {
    // A station still trying to connect would hop channels and disturb the access point.
    if (station_.state() != WifiStation::State::Connected) {
      station_.stop();
    }
    // Both interfaces from the start, so connecting later does not change modes under the phone.
    WiFi.mode(WIFI_AP_STA);
    accessPointPassword_ = settings_.accessPointPassword();
    if (!WiFi.softAP(DeviceNames::setupAccessPoint, accessPointPassword_.c_str())) {
      return false;
    }
    // Every host name resolves to the board, so that phones offer the setup page by themselves.
    dns_.start(53, "*", WiFi.softAPIP());
    addRoutes();
    server_.begin();
    // Ready for the page's network list by the time a phone has joined.
    station_.startScan();
    notice_ = "";
    open_ = true;
    state_ = State::Waiting;
    return true;
  }

  // Closes the access point. An unfinished connection attempt is abandoned.
  void end() {
    if (state_ == State::Connecting) {
      station_.stop();
    }
    close();
    state_ = State::Off;
  }

  void update() {
    if (!open_) {
      return;
    }
    station_.scanResult();
    server_.handleClient();
    if (state_ == State::Connecting) {
      followConnection();
    } else if (state_ == State::Connected && millis() - connectedAt_ >= closeDelayMs_) {
      // The page has had time to show the result.
      close();
      state_ = State::Finished;
    }
  }

  State state() const {
    return state_;
  }

  bool open() const {
    return open_;
  }

  const String &accessPointPassword() const {
    return accessPointPassword_;
  }

  // Network name last submitted on the page.
  const String &ssid() const {
    return ssid_;
  }

  // Why the last attempt failed.
  const char *problem() const {
    return problem_;
  }

  // True once after the page saved a new Bluetooth name.
  bool takeRename() {
    bool renamed = renamed_;
    renamed_ = false;
    return renamed;
  }

private:
  static constexpr uint32_t connectTimeoutMs_ = 20000;
  static constexpr uint32_t closeDelayMs_ = 10000;

  void addRoutes() {
    if (routesAdded_) {
      return;
    }
    // Covers every route, including unknown addresses. Other senders get no answer.
    server_.addMiddleware([](WebServer &server, Middleware::Callback next) {
      return fromAccessPoint(server.client()) ? next() : true;
    });
    server_.on("/", HTTP_GET, [this]() {
      sendPage();
    });
    server_.on("/save", HTTP_POST, [this]() {
      save();
    });
    server_.on("/status", HTTP_GET, [this]() {
      server_.send(200, "text/plain; charset=utf-8", statusText());
    });
    server_.on("/networks", HTTP_GET, [this]() {
      server_.send(200, "text/html; charset=utf-8", networkOptions());
    });
    server_.on("/scan", HTTP_POST, [this]() {
      // A scan would abandon a connection attempt in progress.
      if (state_ != State::Connecting) {
        station_.startScan();
      }
      server_.send(204, "text/plain", "");
    });
    // Phones probe other addresses to find a captive portal; redirecting them opens the setup page.
    server_.onNotFound([this]() {
      server_.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
      server_.send(302, "text/plain", "");
    });
    routesAdded_ = true;
  }

  // The server listens on every interface, and lwIP also accepts packets for the access point's address that arrive from the home network.
  // So a request must be addressed to the access point and come from a device that joined it, whose replies go out only through the access point.
  static bool fromAccessPoint(NetworkClient &client) {
    wifi_sta_list_t joined = {};
    if (client.localIP() != WiFi.softAPIP() || esp_wifi_ap_get_sta_list(&joined) != ESP_OK) {
      return false;
    }
    esp_netif_pair_mac_ip_t leases[ESP_WIFI_MAX_CONN_NUM] = {};
    for (int i = 0; i < joined.num; i++) {
      memcpy(leases[i].mac, joined.sta[i].mac, sizeof(leases[i].mac));
    }
    if (esp_netif_dhcps_get_clients_by_mac(WiFi.AP.netif(), joined.num, leases) != ESP_OK) {
      return false;
    }
    IPAddress sender = client.remoteIP();
    for (int i = 0; i < joined.num; i++) {
      if (leases[i].ip.addr != 0 && sender == IPAddress(leases[i].ip.addr)) {
        return true;
      }
    }
    return false;
  }

  void sendPage() {
    String page = F("<!DOCTYPE html><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>Board setup</title><body style=\"font-family:sans-serif\"><h2>Board setup</h2><p id=\"status\">");
    page += escape(statusText());
    page += F("</p><form method=\"post\" action=\"/save\"><p>Networks the knob can see<br><select id=\"networks\" onchange=\"if(this.value)this.form.ssid.value=this.value\"><option value=\"\">Scanning...</option></select>"
      " <button type=\"button\" onclick=\"scan()\">Scan again</button></p><p>Wi-Fi network name<br><input name=\"ssid\" maxlength=\"32\" autocapitalize=\"off\" autocorrect=\"off\"></p>"
      "<p>Wi-Fi password<br><input name=\"password\" type=\"password\" maxlength=\"64\"></p><p>Bluetooth name<br><input name=\"blename\" maxlength=\"29\" value=\"");
    page += escape(settings_.bluetoothName());
    page += F("\"></p><p><button>Save</button></p></form><p>Leave the network name empty to change only the Bluetooth name.</p>"
      "<script>var list=document.getElementById('networks');"
      "function load(){fetch('/networks').then(function(r){return r.text()}).then(function(t){if(t){list.innerHTML=t}else{setTimeout(load,1000)}}).catch(function(){setTimeout(load,2000)})}"
      "function scan(){list.innerHTML='<option value=\"\">Scanning...</option>';fetch('/scan',{method:'POST'}).then(load)}load();"
      "setInterval(function(){fetch('/status').then(function(r){return r.text()}).then(function(t){document.getElementById('status').textContent=t}).catch(function(){})},2000)</script>");
    server_.sendHeader("Cache-Control", "no-store");
    server_.send(200, "text/html; charset=utf-8", page);
  }

  // Options of the network list, or an empty string while the scan runs, so that the page asks again.
  String networkOptions() {
    int count = station_.scanResult();
    if (count == WIFI_SCAN_RUNNING) {
      return "";
    }
    String options = count < 0 ? "<option value=\"\">Scan failed</option>" : count == 0 ? "<option value=\"\">No networks found</option>" : "<option value=\"\">Choose a network</option>";
    for (int i = 0; i < count; i++) {
      String name = escape(station_.scanned(i).name);
      options += "<option value=\"" + name + "\">" + name + " (" + String(station_.scanned(i).signal) + "dBm)</option>";
    }
    return options;
  }

  String statusText() const {
    switch (state_) {
      case State::Connecting:
        return "Connecting to " + ssid_ + "...";
      case State::Failed:
        return ssid_ + ": " + problem_ + ". Try again.";
      case State::Connected:
        return "Connected to " + ssid_ + " with address " + WiFi.localIP().toString() + ". The setup network will now close.";
      default:
        return notice_[0] == '\0' ? "Enter your network details." : notice_;
    }
  }

  // Returns what is wrong with the form, or nullptr.
  static const char *check(const String &ssid, const String &password, const String &name) {
    if (ssid.length() > 32) {
      return "A network name has at most 32 bytes.";
    }
    if (ssid.length() == 0 && password.length() > 0) {
      return "Enter the network name too.";
    }
    if (password.length() > 0 && (password.length() < 8 || password.length() > 64)) {
      return "A Wi-Fi password has 8 to 64 characters.";
    }
    if (name.length() > 29) {
      return "The Bluetooth name has at most 29 bytes.";
    }
    return nullptr;
  }

  void save() {
    String ssid = server_.arg("ssid");
    String password = server_.arg("password");
    String name = server_.arg("blename");
    name.trim();
    const char *wrong = check(ssid, password, name);
    bool renamed = false;
    if (wrong == nullptr && name.length() > 0 && name != settings_.bluetoothName()) {
      renamed = settings_.saveBluetoothName(name);
      renamed_ = renamed_ || renamed;
      wrong = renamed ? nullptr : "Could not save the Bluetooth name.";
    }
    if (wrong == nullptr && ssid.length() > 0) {
      connect(ssid, password);
    } else {
      notice_ = wrong != nullptr ? wrong : renamed ? "Bluetooth name saved." : "Nothing to change.";
      if (state_ == State::Failed) {
        state_ = State::Waiting;
      }
    }
    // Reloading the page after a redirect does not send the form again.
    server_.sendHeader("Location", "/");
    server_.send(303, "text/plain", "");
  }

  void connect(const String &ssid, const String &password) {
    ssid_ = ssid;
    password_ = password;
    connectStartedAt_ = millis();
    state_ = State::Connecting;
    if (!station_.connect(ssid_.c_str(), password_.c_str())) {
      fail(station_.failureText());
    }
  }

  void followConnection() {
    if (station_.connectedTo(ssid_)) {
      if (!settings_.saveWifi(ssid_, password_)) {
        fail("Could not save");
        return;
      }
      password_ = "";
      state_ = State::Connected;
      connectedAt_ = millis();
      // The access point, station, Bluetooth and LVGL are all active here, the tightest point for memory.
      Serial.printf("Setup connected; free heap %u bytes, lowest %u\n", static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()));
    } else if (millis() - connectStartedAt_ >= connectTimeoutMs_) {
      fail(station_.failureText());
    }
  }

  void fail(const char *problem) {
    problem_ = problem;
    station_.stop();
    password_ = "";
    state_ = State::Failed;
  }

  void close() {
    if (!open_) {
      return;
    }
    open_ = false;
    server_.stop();
    dns_.stop();
    WiFi.softAPdisconnect(true);
    password_ = "";
  }

  static String escape(const String &text) {
    String escaped;
    for (unsigned i = 0; i < text.length(); i++) {
      switch (text[i]) {
        case '&':
          escaped += "&amp;";
          break;
        case '<':
          escaped += "&lt;";
          break;
        case '>':
          escaped += "&gt;";
          break;
        case '"':
          escaped += "&quot;";
          break;
        default:
          escaped += text[i];
          break;
      }
    }
    return escaped;
  }

  WifiStation &station_;
  Settings &settings_;
  WebServer server_{80};
  DNSServer dns_;
  State state_ = State::Off;
  String accessPointPassword_;
  String ssid_;
  String password_;
  const char *problem_ = "";
  const char *notice_ = "";
  uint32_t connectStartedAt_ = 0;
  uint32_t connectedAt_ = 0;
  bool open_ = false;
  bool routesAdded_ = false;
  bool renamed_ = false;
};
