#pragma once

#include <map>
#include "Arduino.h"

// Flash contents by partition, namespace and key. They outlive Preferences objects, like NVS.
inline std::map<std::string, std::map<std::string, std::map<std::string, std::string>>> fakeNvs;
inline bool fakeNvsWritesFail = false;

class Preferences {
public:
  bool begin(const char *name, bool = false, const char *partition = nullptr) {
    values_ = &fakeNvs[partition != nullptr ? partition : "nvs"][name];
    return true;
  }

  bool isKey(const char *key) {
    return values_->count(key) != 0;
  }

  String getString(const char *key) {
    return isKey(key) ? String((*values_)[key]) : String();
  }

  size_t putString(const char *key, const String &value) {
    if (fakeNvsWritesFail) {
      return 0;
    }
    (*values_)[key] = value;
    return value.length();
  }

private:
  std::map<std::string, std::string> *values_ = nullptr;
};
