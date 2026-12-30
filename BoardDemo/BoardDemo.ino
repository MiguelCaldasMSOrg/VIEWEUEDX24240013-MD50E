#include <lvgl.h>
#include "BleControl.h"
#include "Board.h"
#include "Countdown.h"
#include "DeviceNames.h"
#include "LvglDisplay.h"
#include "Settings.h"
#include "SetupPortal.h"
#include "Ui.h"
#include "WifiStation.h"

// The main menu lists the first six in this order. Wifi is a submenu; the last three are screens it opens.
enum class Mode: uint8_t {
  Value,
  Brightness,
  Timer,
  Info,
  Wifi,
  Bluetooth,
  WifiSetup,
  WifiConnect,
  WifiNetworks
};

// Entries of the Wi-Fi submenu, in order. The Connect entry reads Disconnect while connected.
enum WifiEntry: int {
  wifiConfigure,
  wifiConnect,
  wifiNetworks,
  wifiClear,
  wifiEntryCount
};

constexpr const char *mainMenu[] = {"Value", "Brightness", "Timer", "Info", "Wi-Fi", "Bluetooth"};
constexpr int mainMenuCount = sizeof(mainMenu) / sizeof(mainMenu[0]);
constexpr int brightnessStep = 5;
constexpr int minimumBrightness = 10;
constexpr int timerStepSeconds = 10;
constexpr int minimumTimerSeconds = 10;
constexpr int maximumTimerSeconds = 600;
constexpr int defaultTimerSeconds = 60;
constexpr int networkLines = 6;
constexpr uint32_t alertBlinkMs = 500;
constexpr uint32_t panelRefreshMs = 250;
constexpr char timeZone[] = "UTC0";

Board board;
Ui ui;
Countdown countdown;
Settings settings;
WifiStation wifiStation;
BleControl bleControl;
SetupPortal setupPortal(wifiStation, settings);
Mode mode = Mode::Value;
bool menuOpen = false;
int menuSelection = 0;
int wifiSelection = wifiConfigure;
const char *wifiMenuHint = "HOLD: BACK";
bool bootSetup = false;
int firstNetwork = 0;
String bluetoothName;
int value = 0;
int brightness = 100;
uint32_t alertStartedAt = 0;
bool alertBright = false;
uint32_t panelShownAt = 0;

void setBacklight(int percent) {
  if (!board.setBacklightBrightness(percent)) {
    Serial.println("Backlight PWM write failed");
  }
}

void describeDevice(char *text, size_t size) {
  unsigned uptime = millis() / 1000;
  unsigned revision = ESP.getChipRevision();
  snprintf(text, size, "%s v%u.%u\nFlash %uMB\nFree %uKB\nUp %u:%02u:%02u", ESP.getChipModel(), revision / 100, revision % 100, static_cast<unsigned>(ESP.getFlashChipSize() / 1048576), static_cast<unsigned>(ESP.getFreeHeap() / 1024), uptime / 3600, uptime / 60 % 60, uptime % 60);
}

void describeSetup(char *text, size_t size) {
  String address = WiFi.softAPIP().toString();
  const char *key = setupPortal.accessPointPassword().c_str();
  switch (setupPortal.state()) {
    case SetupPortal::State::Off:
      snprintf(text, size, setupPortal.accessPointPassword().length() == 0 ? "Starting" : "Setup unavailable");
      break;
    case SetupPortal::State::Waiting:
      snprintf(text, size, "Join Wi-Fi\n%s\nKey %s\nOpen %s", DeviceNames::setupAccessPoint, key, address.c_str());
      break;
    case SetupPortal::State::Connecting:
      snprintf(text, size, "Connecting to\n%s", setupPortal.ssid().c_str());
      break;
    case SetupPortal::State::Failed:
      snprintf(text, size, "%s\n%s\nKey %s\nOpen %s", setupPortal.problem(), DeviceNames::setupAccessPoint, key, address.c_str());
      break;
    case SetupPortal::State::Connected:
    case SetupPortal::State::Finished:
      snprintf(text, size, "Connected\n%s\n%s%s", setupPortal.ssid().c_str(), wifiStation.address().toString().c_str(), setupPortal.open() ? "\nClosing setup" : "");
      break;
  }
}

void describeConnection(char *text, size_t size) {
  switch (wifiStation.state()) {
    case WifiStation::State::Off:
      snprintf(text, size, "Not connected");
      break;
    case WifiStation::State::Connecting: {
      // While retrying after a failure, say why.
      const char *problem = wifiStation.lastProblem();
      snprintf(text, size, "Connecting to\n%s%s%s", wifiStation.ssid().c_str(), problem[0] == '\0' ? "" : "\n", problem);
      break;
    }
    case WifiStation::State::NetworkNotFound:
      snprintf(text, size, "Network not found\n%s", wifiStation.ssid().c_str());
      break;
    case WifiStation::State::Failed:
      snprintf(text, size, "Connection failed\n%s", wifiStation.ssid().c_str());
      break;
    case WifiStation::State::Connected: {
      char clock[24] = "";
      struct tm time = {};
      // strftime returns 0 and leaves the buffer undefined if the text does not fit.
      if (!wifiStation.localTime(time) || strftime(clock, sizeof(clock), "%H:%M:%S %Z", &time) == 0) {
        snprintf(clock, sizeof(clock), "Syncing time");
      }
      snprintf(text, size, "Connected\n%s\n%s\n%ddBm\n%s", wifiStation.ssid().c_str(), wifiStation.address().toString().c_str(), wifiStation.signal(), clock);
      break;
    }
  }
}

void describeNetworks(char *text, size_t size) {
  int count = wifiStation.scanResult();
  if (count < 0) {
    snprintf(text, size, count == WIFI_SCAN_RUNNING ? "Scanning" : "Scan failed");
    return;
  }
  if (count == 0) {
    snprintf(text, size, "No networks");
    return;
  }
  size_t used = 0;
  for (int i = firstNetwork; i < count && i < firstNetwork + networkLines && used < size; i++) {
    const WifiStation::ScannedNetwork &network = wifiStation.scanned(i);
    // Long names are cut short, without splitting a UTF-8 character.
    int length = network.name.length();
    if (length > 18) {
      length = 16;
      while (length > 0 && (network.name[length] & 0xc0) == 0x80) {
        length--;
      }
    }
    used += snprintf(text + used, size - used, "%s%.*s%s  %d", i == firstNetwork ? "" : "\n", length, network.name.c_str(), length < static_cast<int>(network.name.length()) ? ".." : "", network.signal);
  }
}

void describeBluetooth(char *text, size_t size) {
  switch (bleControl.state()) {
    case BleControl::State::Off:
      snprintf(text, size, "Not started");
      break;
    case BleControl::State::Advertising:
      snprintf(text, size, "Advertising\n%s", bluetoothName.c_str());
      break;
    case BleControl::State::Connected:
      snprintf(text, size, "Connected\n%s", bluetoothName.c_str());
      break;
  }
}

bool isConnected() {
  return wifiStation.state() == WifiStation::State::Connected;
}

// Connect and Clear need saved credentials.
uint32_t dimmedWifiEntries() {
  return settings.hasWifi() ? 0 : 1u << wifiConnect | 1u << wifiClear;
}

void showWifiMenu() {
  const char *entries[wifiEntryCount] = {"Configure", isConnected() ? "Disconnect" : "Connect", "Networks", "Clear"};
  ui.showMenu("WI-FI", entries, wifiEntryCount, wifiSelection, dimmedWifiEntries(), wifiMenuHint);
}

void showContent() {
  char text[256] = "";
  switch (mode) {
    case Mode::Value:
      snprintf(text, sizeof(text), "%d", value);
      ui.setGauge(value, 100, text);
      break;
    case Mode::Brightness:
      snprintf(text, sizeof(text), "%d%%", brightness);
      ui.setGauge(brightness, 100, text);
      break;
    case Mode::Timer: {
      uint32_t remaining = countdown.remainingMs(millis());
      unsigned seconds = (remaining + 999) / 1000;
      // The arc shows the fraction of time left; it is full again when time is up.
      int32_t left = countdown.state() == Countdown::State::Done ? 1000 : remaining / countdown.durationSeconds();
      snprintf(text, sizeof(text), "%u:%02u", seconds / 60, seconds % 60);
      ui.setGauge(left, 1000, text);
      break;
    }
    case Mode::Info:
      describeDevice(text, sizeof(text));
      ui.showPanel("DEVICE", text, "HOLD: MENU");
      break;
    case Mode::Wifi:
      showWifiMenu();
      break;
    case Mode::Bluetooth:
      describeBluetooth(text, sizeof(text));
      ui.showPanel("BLUETOOTH", text, "HOLD: MENU");
      break;
    case Mode::WifiSetup:
      describeSetup(text, sizeof(text));
      ui.showPanel("SETUP", text, bootSetup ? "HOLD: MENU" : "HOLD: BACK");
      break;
    case Mode::WifiConnect:
      describeConnection(text, sizeof(text));
      ui.showPanel("WI-FI", text, isConnected() ? "HOLD: BACK" : "PRESS: RETRY\nHOLD: BACK");
      break;
    case Mode::WifiNetworks:
      describeNetworks(text, sizeof(text));
      ui.showPanel("NETWORKS", text, "PRESS: RESCAN\nHOLD: BACK", &lv_font_montserrat_14);
      break;
  }
  panelShownAt = millis();
}

void showScreen() {
  if (menuOpen) {
    ui.showMenu("MENU", mainMenu, mainMenuCount, menuSelection, 0, "");
    return;
  }
  switch (mode) {
    case Mode::Value:
      ui.showGauge("VALUE", Ui::cyan, "PRESS: SWITCH\nHOLD: MENU");
      break;
    case Mode::Brightness:
      ui.showGauge("BRIGHTNESS", Ui::amber, "PRESS: SWITCH\nHOLD: MENU");
      break;
    case Mode::Timer:
      switch (countdown.state()) {
        case Countdown::State::Idle:
          ui.showGauge("SET TIMER", Ui::green, "PRESS: START\nHOLD: MENU");
          break;
        case Countdown::State::Running:
          ui.showGauge("RUNNING", Ui::green, "PRESS: PAUSE\nHOLD: MENU");
          break;
        case Countdown::State::Paused:
          ui.showGauge("PAUSED", Ui::amber, "PRESS: RESUME\nHOLD: MENU");
          break;
        case Countdown::State::Done:
          ui.showGauge("TIME UP", Ui::red, "PRESS: DISMISS\nHOLD: MENU");
          break;
      }
      break;
    case Mode::Info:
    case Mode::Wifi:
    case Mode::Bluetooth:
    case Mode::WifiSetup:
    case Mode::WifiConnect:
    case Mode::WifiNetworks:
      break;
  }
  showContent();
}

void startAlert(uint32_t now) {
  mode = Mode::Timer;
  menuOpen = false;
  alertStartedAt = now;
  alertBright = true;
  setBacklight(100);
  showScreen();
}

void blinkAlert(uint32_t now) {
  bool bright = (now - alertStartedAt) / alertBlinkMs % 2 == 0;
  if (bright != alertBright) {
    alertBright = bright;
    setBacklight(bright ? 100 : minimumBrightness);
  }
}

void stopAlert() {
  countdown.set(countdown.durationSeconds());
  setBacklight(brightness);
}

void openMenu() {
  if (countdown.state() == Countdown::State::Done) {
    stopAlert();
  }
  menuOpen = true;
  menuSelection = static_cast<int>(mode > Mode::Bluetooth ? Mode::Wifi : mode);
  showScreen();
}

// Long press goes up one level: from a Wi-Fi screen to the Wi-Fi menu, otherwise to the main menu.
void goBack() {
  if (mode == Mode::WifiSetup && bootSetup) {
    bootSetup = false;
    mode = Mode::Value;
    openMenu();
  } else if (mode > Mode::Bluetooth) {
    wifiMenuHint = "HOLD: BACK";
    mode = Mode::Wifi;
    showScreen();
  } else {
    openMenu();
  }
}

// Moves one entry per detent, skipping dimmed entries and stopping at both ends.
int moveSelection(int selection, int steps, int count, uint32_t dimmed) {
  int direction = steps > 0 ? 1 : -1;
  for (int i = 0; i != steps; i += direction) {
    int next = selection + direction;
    while (next >= 0 && next < count && (dimmed & (1u << next)) != 0) {
      next += direction;
    }
    if (next < 0 || next >= count) {
      break;
    }
    selection = next;
  }
  return selection;
}

void handleMenu(int steps, bool shortPress) {
  if (steps != 0) {
    menuSelection = moveSelection(menuSelection, steps, mainMenuCount, 0);
    showScreen();
  }
  if (shortPress) {
    menuOpen = false;
    mode = static_cast<Mode>(menuSelection);
    wifiSelection = wifiConfigure;
    wifiMenuHint = "HOLD: BACK";
    showScreen();
  }
}

// Connects with the saved credentials unless already connected with them.
void connectSaved() {
  String ssid;
  String password;
  if (settings.loadWifi(ssid, password) && !wifiStation.connectedTo(ssid)) {
    if (!wifiStation.connect(ssid.c_str(), password.c_str())) {
      Serial.println("Wi-Fi not started");
    }
  }
}

void startScan() {
  firstNetwork = 0;
  wifiStation.startScan();
}

void chooseWifiEntry() {
  switch (wifiSelection) {
    case wifiConfigure:
      mode = Mode::WifiSetup;
      if (!setupPortal.begin()) {
        Serial.println("Setup access point not started");
      }
      break;
    case wifiConnect:
      if (isConnected()) {
        // Stays disconnected until Connect or the next boot.
        wifiStation.stop();
        wifiMenuHint = "DISCONNECTED";
      } else {
        connectSaved();
        mode = Mode::WifiConnect;
      }
      break;
    case wifiNetworks:
      startScan();
      mode = Mode::WifiNetworks;
      break;
    case wifiClear:
      wifiStation.stop();
      wifiMenuHint = settings.clearWifi() ? "CLEARED" : "NOT CLEARED";
      wifiSelection = wifiConfigure;
      break;
  }
  showScreen();
}

void setBrightness(int next) {
  next = constrain(next, minimumBrightness, 100);
  // While the alert blinks the backlight, only remember the level; dismissing the alert applies it.
  if (next != brightness && countdown.state() != Countdown::State::Done && !board.setBacklightBrightness(next)) {
    Serial.println("Backlight PWM write failed");
    return;
  }
  brightness = next;
}

void adjust(int steps) {
  if (mode == Mode::Value) {
    value = constrain(value + steps, 0, 100);
  } else {
    setBrightness(brightness + steps * brightnessStep);
  }
  showContent();
}

void applyBluetoothWrites() {
  int written = 0;
  bool changed = false;
  if (bleControl.takeValue(written)) {
    value = constrain(written, 0, 100);
    changed = true;
  }
  if (bleControl.takeBrightness(written)) {
    setBrightness(written);
    changed = true;
  }
  if (changed && !menuOpen && (mode == Mode::Value || mode == Mode::Brightness)) {
    showContent();
  }
}

void handleScreen(int steps, bool shortPress, uint32_t now) {
  switch (mode) {
    case Mode::Value:
    case Mode::Brightness:
      if (steps != 0) {
        adjust(steps);
      }
      if (shortPress) {
        mode = mode == Mode::Value ? Mode::Brightness : Mode::Value;
        showScreen();
      }
      break;
    case Mode::Timer:
      // Turning while paused discards the paused time and sets a new duration.
      if (steps != 0 && countdown.state() != Countdown::State::Running) {
        int seconds = static_cast<int>(countdown.durationSeconds()) + steps * timerStepSeconds;
        countdown.set(constrain(seconds, minimumTimerSeconds, maximumTimerSeconds));
        showScreen();
      }
      if (shortPress) {
        countdown.toggle(now);
        showScreen();
      }
      break;
    case Mode::Wifi:
      if (steps != 0) {
        wifiSelection = moveSelection(wifiSelection, steps, wifiEntryCount, dimmedWifiEntries());
        wifiMenuHint = "HOLD: BACK";
        showScreen();
      }
      if (shortPress) {
        chooseWifiEntry();
      }
      break;
    case Mode::WifiConnect:
      if (shortPress) {
        connectSaved();
        showContent();
      }
      break;
    case Mode::WifiNetworks:
      if (steps != 0) {
        firstNetwork = constrain(firstNetwork + steps, 0, max(wifiStation.scanResult() - networkLines, 0));
        showContent();
      }
      if (shortPress) {
        startScan();
        showContent();
      }
      break;
    case Mode::Info:
    case Mode::Bluetooth:
    case Mode::WifiSetup:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  if (!board.begin() || !LvglDisplay::begin(board.display())) {
    Serial.println("Board initialization failed");
    while (true) {
      delay(1000);
    }
  }
  countdown.set(defaultTimerSeconds);
  ui.begin();
  if (!settings.begin()) {
    Serial.println("Wi-Fi credential storage unavailable");
  }
  wifiStation.begin(timeZone);
  // With saved credentials the board connects in the background; until then, every boot starts Wi-Fi setup.
  bootSetup = !settings.hasWifi();
  if (bootSetup) {
    mode = Mode::WifiSetup;
  }
  showScreen();
  // Draw the first screen before the radios start, which takes a moment.
  lv_timer_handler();
  bluetoothName = settings.bluetoothName();
  if (!bleControl.begin(bluetoothName.c_str())) {
    Serial.println("Bluetooth not started");
  }
  if (!bootSetup) {
    // A failure is only shown on the Connect screen; setup stays available from the Wi-Fi menu.
    connectSaved();
  } else if (!setupPortal.begin()) {
    Serial.println("Setup access point not started");
  }
}

void loop() {
  uint32_t now = millis();
  setupPortal.update();
  if (setupPortal.takeRename()) {
    bluetoothName = settings.bluetoothName();
    bleControl.rename(bluetoothName.c_str());
  }
  applyBluetoothWrites();
  ui.showPairing(bleControl.passkey());
  int steps = board.readEncoder();
  ButtonEvent event = board.readButton();
  // Press actions run on release so that a long press does not trigger them. DoubleClick is the second of two quick short presses.
  bool shortPress = event == ButtonEvent::Click || event == ButtonEvent::DoubleClick;
  if (countdown.update(now)) {
    startAlert(now);
  }
  if (event == ButtonEvent::LongPress && !menuOpen) {
    goBack();
  } else if (countdown.state() == Countdown::State::Done) {
    // Only a press dismisses, so a turn already in progress cannot hide the alert.
    if (shortPress) {
      stopAlert();
      showScreen();
    } else {
      blinkAlert(now);
    }
  } else if (menuOpen) {
    handleMenu(steps, shortPress);
  } else {
    handleScreen(steps, shortPress, now);
  }
  // The access point stays open only while the setup screen is shown.
  if (mode != Mode::WifiSetup && setupPortal.open()) {
    setupPortal.end();
  }
  if (!menuOpen) {
    if (mode == Mode::Timer && countdown.state() == Countdown::State::Running) {
      showContent();
    } else if (mode >= Mode::Info && now - panelShownAt >= panelRefreshMs) {
      showContent();
    }
  }
  bleControl.publish(value, brightness);
  lv_timer_handler();
  delay(1);
}
