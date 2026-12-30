#pragma once

// Default names, kept in Git. The Bluetooth name can also be changed on the Wi-Fi setup page.
namespace DeviceNames {
  constexpr char setupAccessPoint[] = "MiguelKnobAP";
  constexpr char bluetooth[] = "MiguelKnobBLE";

  static_assert(sizeof(setupAccessPoint) <= 33, "A Wi-Fi network name has at most 32 bytes");
  static_assert(sizeof(bluetooth) <= 30, "The Bluetooth name has at most 29 bytes, to fit in the scan response");
}
