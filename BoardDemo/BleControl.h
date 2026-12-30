#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLESecurity.h>
#include <BLEServer.h>
#include <atomic>
#include <services/gap/ble_svc_gap.h>

// BLE peripheral exposing two one-byte numbers, the demo value and the brightness. Any client can read and subscribe.
// Writing requires pairing: passkey() then holds a new random code to show here and type on the other device.
// The BLE callbacks run on the Bluetooth task, so they only record what happened for loop() to apply.
class BleControl: private BLEServerCallbacks, private BLECharacteristicCallbacks, private BLESecurityCallbacks {
public:
  static constexpr const char *serviceUuid = "aaa9cfe6-6de1-433b-be77-fb93bdbfd349";
  static constexpr const char *valueUuid = "432f7a67-650b-432f-b9ef-5d1bf07fe01e";
  static constexpr const char *brightnessUuid = "8d00dcbe-864a-42fb-b0fa-728f45d11c6f";
  static constexpr int32_t noPasskey = -1;

  enum class State: uint8_t {
    Off,
    Advertising,
    Connected
  };

  bool begin(const char *name) {
    if (!BLEDevice::init(name)) {
      return false;
    }
    // This device shows a passkey and the other one enters it, so a pairing that skips the passkey cannot write.
    BLESecurity::setCapability(ESP_IO_CAP_OUT);
    BLESecurity::setAuthenticationMode(true, true, true);
    // A new random passkey for every pairing.
    BLESecurity::setPassKey(false);
    BLESecurity::regenPassKeyOnConnect(true);
    // Pair only when a client first writes, so reading needs no pairing.
    BLESecurity::setForceAuthentication(false);
    BLEDevice::setSecurityCallbacks(this);
    BLEServer *server = BLEDevice::createServer();
    server->setCallbacks(this);
    server->advertiseOnDisconnect(true);
    BLEService *service = server->createService(serviceUuid);
    value_ = createNumber(service, valueUuid);
    brightness_ = createNumber(service, brightnessUuid);
    service->start();
    // The 128-bit service UUID takes most of the advertisement, so the name goes in the scan response.
    BLEAdvertisementData advertisement;
    advertisement.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
    advertisement.setCompleteServices(BLEUUID(serviceUuid));
    BLEDevice::getAdvertising()->setAdvertisementData(advertisement);
    setScanResponseName(name);
    BLEDevice::startAdvertising();
    started_ = true;
    return true;
  }

  // Changes the advertised and reported name without restarting Bluetooth.
  void rename(const char *name) {
    if (!started_) {
      return;
    }
    ble_svc_gap_device_name_set(name);
    BLEDevice::getAdvertising()->stop();
    setScanResponseName(name);
    // While a client is connected, advertising starts again when it disconnects.
    if (!connected_) {
      BLEDevice::startAdvertising();
    }
  }

  State state() const {
    if (!started_) {
      return State::Off;
    }
    return connected_ ? State::Connected : State::Advertising;
  }

  // The code to enter on the other device while it pairs, otherwise noPasskey.
  int32_t passkey() const {
    return passkey_;
  }

  // Each returns true when a client wrote a one-byte number since the last call. The caller checks the range.
  bool takeValue(int &written) {
    return take(pendingValue_, publishedValue_, written);
  }

  bool takeBrightness(int &written) {
    return take(pendingBrightness_, publishedBrightness_, written);
  }

  // Updates what clients read and notifies subscribers, only for numbers that changed or were written.
  void publish(int value, int brightness) {
    publishNumber(value_, publishedValue_, value);
    publishNumber(brightness_, publishedBrightness_, brightness);
  }

private:
  static constexpr int none_ = -1;
  static constexpr int invalid_ = -2;

  BLECharacteristic *createNumber(BLEService *service, const char *uuid) {
    uint32_t properties = BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_ENC | BLECharacteristic::PROPERTY_WRITE_AUTHEN;
    BLECharacteristic *characteristic = service->createCharacteristic(uuid, properties);
    characteristic->setCallbacks(this);
    return characteristic;
  }

  static bool take(std::atomic<int> &pending, int &published, int &written) {
    int number = pending.exchange(none_);
    if (number == none_) {
      return false;
    }
    // A write replaces the stored bytes, so publish the real number again even if it did not change.
    published = none_;
    if (number == invalid_) {
      return false;
    }
    written = number;
    return true;
  }

  static void publishNumber(BLECharacteristic *characteristic, int &published, int number) {
    if (characteristic == nullptr || published == number) {
      return;
    }
    uint8_t byte = static_cast<uint8_t>(number);
    characteristic->setValue(&byte, 1);
    characteristic->notify();
    published = number;
  }

  using BLEServerCallbacks::onConnect;
  using BLEServerCallbacks::onDisconnect;
  using BLECharacteristicCallbacks::onWrite;
  using BLESecurityCallbacks::onAuthenticationComplete;

  static void setScanResponseName(const char *name) {
    BLEAdvertisementData response;
    response.setName(name);
    BLEDevice::getAdvertising()->setScanResponseData(response);
  }

  void onConnect(BLEServer *) override {
    connected_ = true;
  }

  void onDisconnect(BLEServer *) override {
    connected_ = false;
    passkey_ = noPasskey;
  }

  void onPassKeyNotify(uint32_t passkey) override {
    passkey_ = static_cast<int32_t>(passkey);
  }

  void onAuthenticationComplete(ble_gap_conn_desc *, int) override {
    passkey_ = noPasskey;
  }

  void onWrite(BLECharacteristic *characteristic) override {
    int number = characteristic->getLength() == 1 ? characteristic->getData()[0] : invalid_;
    if (characteristic == value_) {
      pendingValue_ = number;
    } else {
      pendingBrightness_ = number;
    }
  }

  BLECharacteristic *value_ = nullptr;
  BLECharacteristic *brightness_ = nullptr;
  int publishedValue_ = none_;
  int publishedBrightness_ = none_;
  std::atomic<int> pendingValue_{none_};
  std::atomic<int> pendingBrightness_{none_};
  std::atomic<int32_t> passkey_{noPasskey};
  std::atomic<bool> connected_{false};
  bool started_ = false;
};
