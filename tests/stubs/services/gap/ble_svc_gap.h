#pragma once

#include "BLEDevice.h"

inline int ble_svc_gap_device_name_set(const char *name) {
  fakeBle.gapName = name;
  return 0;
}
