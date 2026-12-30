#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

constexpr int ESP_IO_CAP_OUT = 0;
constexpr int ESP_IO_CAP_NONE = 3;
constexpr uint8_t BLE_HS_ADV_F_DISC_GEN = 0x02;
constexpr uint8_t BLE_HS_ADV_F_BREDR_UNSUP = 0x04;

struct ble_gap_conn_desc {
};

class BLECharacteristic;
class BLEServer;

class BLESecurityCallbacks {
public:
  virtual ~BLESecurityCallbacks() = default;

  virtual void onPassKeyNotify(uint32_t) {
  }

  virtual void onAuthenticationComplete(ble_gap_conn_desc *) {
  }

  virtual void onAuthenticationComplete(ble_gap_conn_desc *, int) {
  }
};

class BLECharacteristicCallbacks {
public:
  virtual ~BLECharacteristicCallbacks() = default;

  virtual void onWrite(BLECharacteristic *) {
  }
};

class BLEServerCallbacks {
public:
  virtual ~BLEServerCallbacks() = default;

  virtual void onConnect(BLEServer *) {
  }

  virtual void onDisconnect(BLEServer *) {
  }
};

class BLECharacteristic {
public:
  static constexpr uint32_t PROPERTY_READ = 1 << 0;
  static constexpr uint32_t PROPERTY_WRITE = 1 << 1;
  static constexpr uint32_t PROPERTY_NOTIFY = 1 << 2;
  static constexpr uint32_t PROPERTY_WRITE_NR = 1 << 3;
  static constexpr uint32_t PROPERTY_WRITE_ENC = 1 << 4;
  static constexpr uint32_t PROPERTY_WRITE_AUTHEN = 1 << 5;
  static constexpr uint32_t PROPERTY_READ_ENC = 1 << 6;
  static constexpr uint32_t PROPERTY_READ_AUTHEN = 1 << 7;

  std::string uuid;
  uint32_t properties = 0;
  std::vector<uint8_t> stored;
  int notifications = 0;
  BLECharacteristicCallbacks *callbacks = nullptr;

  void setCallbacks(BLECharacteristicCallbacks *newCallbacks) {
    callbacks = newCallbacks;
  }

  void setValue(const uint8_t *data, size_t size) {
    stored.assign(data, data + size);
  }

  uint8_t *getData() {
    return stored.data();
  }

  size_t getLength() const {
    return stored.size();
  }

  void notify() {
    notifications++;
  }

  // A client write, delivered like the real stack: the bytes are stored, then the callback runs.
  void write(const std::vector<uint8_t> &data) {
    stored = data;
    callbacks->onWrite(this);
  }
};

class BLEService {
public:
  std::string uuid;
  bool started = false;
  std::deque<BLECharacteristic> characteristics;

  BLECharacteristic *createCharacteristic(const char *characteristicUuid, uint32_t properties) {
    characteristics.emplace_back();
    characteristics.back().uuid = characteristicUuid;
    characteristics.back().properties = properties;
    return &characteristics.back();
  }

  bool start() {
    started = true;
    return true;
  }
};

class BLEServer {
public:
  BLEServerCallbacks *callbacks = nullptr;
  bool restartsAdvertising = false;
  BLEService service;

  void setCallbacks(BLEServerCallbacks *newCallbacks) {
    callbacks = newCallbacks;
  }

  void advertiseOnDisconnect(bool enable) {
    restartsAdvertising = enable;
  }

  BLEService *createService(const char *uuid) {
    service.uuid = uuid;
    return &service;
  }
};

class BLEUUID {
public:
  std::string value;

  BLEUUID(const char *text): value(text) {
  }
};

class BLEAdvertisementData {
public:
  std::string serviceUuid;
  std::string name;
  uint8_t flags = 0;

  void setFlags(uint8_t value) {
    flags = value;
  }

  void setCompleteServices(const BLEUUID &uuid) {
    serviceUuid = uuid.value;
  }

  void setName(const std::string &text) {
    name = text;
  }
};

struct FakeBle {
  bool initialized = false;
  bool advertising = false;
  std::string name;
  std::string gapName;
  std::string serviceUuid;
  std::string scanResponseName;
  uint8_t flags = 0;
  int capability = ESP_IO_CAP_NONE;
  bool bonding = false;
  bool mitm = false;
  bool secureConnections = false;
  bool staticPasskey = true;
  bool regenerates = false;
  bool forceAuthentication = true;
  BLESecurityCallbacks *securityCallbacks = nullptr;
  BLEServer server;
};

inline FakeBle fakeBle;

class BLEAdvertising {
public:
  bool setAdvertisementData(const BLEAdvertisementData &data) {
    fakeBle.serviceUuid = data.serviceUuid;
    fakeBle.flags = data.flags;
    return true;
  }

  bool setScanResponseData(const BLEAdvertisementData &data) {
    fakeBle.scanResponseName = data.name;
    return true;
  }

  bool stop() {
    fakeBle.advertising = false;
    return true;
  }
};

class BLEDevice {
public:
  static bool init(const std::string &name) {
    fakeBle.initialized = true;
    fakeBle.name = name;
    fakeBle.gapName = name;
    return true;
  }

  static BLEServer *createServer() {
    return &fakeBle.server;
  }

  static void setSecurityCallbacks(BLESecurityCallbacks *callbacks) {
    fakeBle.securityCallbacks = callbacks;
  }

  static BLEAdvertising *getAdvertising() {
    static BLEAdvertising advertising;
    return &advertising;
  }

  static void startAdvertising() {
    fakeBle.advertising = true;
  }
};

class BLESecurity {
public:
  static void setCapability(uint8_t capability) {
    fakeBle.capability = capability;
  }

  static void setAuthenticationMode(bool bonding, bool mitm, bool secureConnections) {
    fakeBle.bonding = bonding;
    fakeBle.mitm = mitm;
    fakeBle.secureConnections = secureConnections;
  }

  static void setPassKey(bool isStatic, uint32_t = 123456) {
    fakeBle.staticPasskey = isStatic;
  }

  static void regenPassKeyOnConnect(bool enable) {
    fakeBle.regenerates = enable;
  }

  static void setForceAuthentication(bool force) {
    fakeBle.forceAuthentication = force;
  }
};
