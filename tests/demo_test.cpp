#include <cassert>
#include <cstring>
#include "Arduino.h"

FakeSerial Serial;
FakeEsp ESP;
int pins[32];
uint32_t now = 0;
uint32_t duty = 0;
bool attachSucceeds = true;
bool writeSucceeds = true;
bool displayBeginSucceeds = true;
uint16_t framebuffer[240 * 240];
void (*handlers[32])(void *) = {};
void *handlerArguments[32] = {};

void pinMode(int pin, int mode) {
  if (mode == INPUT_PULLUP) {
    pins[pin] = HIGH;
  }
}

int digitalRead(int pin) {
  return pins[pin];
}

uint32_t millis() {
  return now;
}

void delay(uint32_t duration) {
  now += duration;
}

bool ledcAttach(uint8_t, uint32_t, uint8_t) {
  return attachSucceeds;
}

bool ledcWrite(uint8_t, uint32_t value) {
  if (!writeSucceeds) {
    return false;
  }
  duty = value;
  return true;
}

void attachInterruptArg(uint8_t pin, void (*handler)(void *), void *argument, int) {
  handlers[pin] = handler;
  handlerArguments[pin] = argument;
}

void noInterrupts() {
}

void interrupts() {
}

#include "../BoardDemo/BoardDemo.ino"

void writePin(int pin, int level) {
  if (pins[pin] == level) {
    return;
  }
  pins[pin] = level;
  if (handlers[pin] != nullptr) {
    handlers[pin](handlerArguments[pin]);
  }
}

// One detent, delivered through the pin interrupts without running loop().
void detent(bool clockwise) {
  int first = clockwise ? BoardPins::encoderB : BoardPins::encoderA;
  int second = clockwise ? BoardPins::encoderA : BoardPins::encoderB;
  writePin(first, LOW);
  writePin(second, LOW);
  writePin(first, HIGH);
  writePin(second, HIGH);
}

void turn(int steps) {
  for (int i = 0; i < (steps < 0 ? -steps : steps); i++) {
    detent(steps > 0);
    loop();
  }
}

void wait(uint32_t duration) {
  now += duration;
  loop();
}

void setButton(bool pressed) {
  pins[BoardPins::button] = pressed ? LOW : HIGH;
  loop();
  wait(30);
}

void press() {
  setButton(true);
  setButton(false);
}

void hold() {
  setButton(true);
  wait(800);
  setButton(false);
}

lv_obj_t *child(int index) {
  return lv_obj_get_child(lv_screen_active(), index);
}

bool labelIs(int index, const char *text) {
  return strcmp(lv_label_get_text(child(index)), text) == 0;
}

// Gauge screen children: arc, "VIEWE", number, caption, hint.
bool onGauge(const char *caption) {
  return lv_obj_check_type(child(0), &lv_arc_class) && labelIs(3, caption);
}

bool numberIs(const char *text) {
  return labelIs(2, text);
}

int arcValue() {
  return lv_arc_get_value(child(0));
}

// Menu screen children: title, the entries (unused ones hidden), hint. Panel screen children: title, text, hint.
bool onMenu(const char *title = "MENU") {
  return lv_obj_get_child_count(lv_screen_active()) == Ui::maxMenuItems + 2 && labelIs(0, title);
}

bool onPanel(const char *title, const std::string &text) {
  return lv_obj_get_child_count(lv_screen_active()) == 3 && labelIs(0, title) && labelIs(1, text.c_str());
}

int selectedItem() {
  for (int i = 0; i < Ui::maxMenuItems; i++) {
    if (!lv_obj_has_flag(child(i + 1), LV_OBJ_FLAG_HIDDEN) && lv_obj_has_state(child(i + 1), LV_STATE_CHECKED)) {
      return i;
    }
  }
  return -1;
}

std::string entry(int index) {
  return lv_label_get_text(child(index + 1));
}

bool dimmed(int index) {
  return lv_obj_has_state(child(index + 1), LV_STATE_DISABLED);
}

bool menuHintIs(const char *text) {
  return labelIs(Ui::maxMenuItems + 1, text);
}

// From a Wi-Fi screen, the first long press goes to the Wi-Fi menu.
void openMainMenu() {
  hold();
  if (!onMenu()) {
    hold();
  }
  assert(onMenu());
}

void openMode(Mode target) {
  openMainMenu();
  turn(static_cast<int>(target) - selectedItem());
  press();
  assert(!onMenu());
}

void openWifiEntry(int wanted) {
  openMode(Mode::Wifi);
  assert(onMenu("WI-FI"));
  while (selectedItem() != wanted) {
    int before = selectedItem();
    turn(wanted > before ? 1 : -1);
    assert(selectedItem() != before);
  }
  press();
}

// A phone joined to the setup network, the board's addresses, and another host on the home network.
const IPAddress phone(192, 168, 4, 2);
const IPAddress accessPointAddress(192, 168, 4, 1);
const IPAddress stationAddress(192, 0, 2, 7);
const IPAddress homeHost(192, 0, 2, 50);

// Sends a request to the setup page and lets loop() serve it.
FakeResponse &request(HTTPMethod method, const std::string &uri, const std::map<std::string, std::string> &arguments = {}, const IPAddress &from = phone, const IPAddress &to = accessPointAddress) {
  assert(fakeWebServer->running);
  fakeWebServer->request(method, uri, arguments, from, to);
  loop();
  return fakeWebServer->response;
}

void submit(const char *ssid, const char *password, const char *name = "") {
  FakeResponse &response = request(HTTP_POST, "/save", {{"ssid", ssid}, {"password", password}, {"blename", name}});
  assert(response.code == 303 && response.headers["Location"] == "/");
}

std::string pageStatus() {
  return request(HTTP_GET, "/status").body;
}

std::string joinText() {
  return "MiguelKnobAP\nKey " + WiFi.apPassword + "\nOpen 192.168.4.1";
}

bool savedWifiIs(const char *ssid, const char *password) {
  std::map<std::string, std::string> &saved = fakeNvs["wificreds"]["wifi"];
  return saved["ssid"] == ssid && saved["password"] == password;
}

bool setupNetworkClosed() {
  return !WiFi.apOpen && !fakeDns.running && !fakeWebServer->running;
}

lv_obj_t *pairingBox() {
  return lv_obj_get_child(lv_layer_top(), 0);
}

bool pairingShown() {
  return !lv_obj_has_flag(pairingBox(), LV_OBJ_FLAG_HIDDEN);
}

void testInitializationFailures() {
  Board failedBoard;
  attachSucceeds = false;
  assert(!failedBoard.begin());
  attachSucceeds = true;
  writeSucceeds = false;
  assert(!failedBoard.begin());
  writeSucceeds = true;
  // The backlight is active-low, so duty 255 is dark and duty 0 is full brightness.
  displayBeginSucceeds = false;
  duty = 0;
  assert(!failedBoard.begin());
  assert(duty == 255);
  displayBeginSucceeds = true;
}

// Without saved credentials, boot opens the setup network and never connects on its own.
void testBootSetup() {
  wait(250);
  assert(WiFi.apOpen && WiFi.apName == "MiguelKnobAP" && WiFi.beginCount == 0 && !WiFi.persistentAtStart);
  assert(WiFi.apPassword.length() == 10 && WiFi.apPassword.find_first_not_of("abcdefghjkmnpqrstuvwxyz23456789") == std::string::npos);
  assert(fakeNvs["nvs"]["demo"]["appassword"] == WiFi.apPassword);
  assert(fakeDns.running && fakeDns.domain == "*" && fakeDns.address == "192.168.4.1" && fakeWebServer->running);
  assert(onPanel("SETUP", "Join Wi-Fi\n" + joinText()) && labelIs(2, "HOLD: MENU"));
  turn(2);
  press();
  assert(onPanel("SETUP", "Join Wi-Fi\n" + joinText()) && value == 0);
}

void testLeaveBootSetup() {
  std::string password = WiFi.apPassword;
  hold();
  assert(onMenu() && selectedItem() == 0 && setupNetworkClosed());
  turn(static_cast<int>(Mode::Wifi));
  press();
  // Connect and Clear are dimmed without saved credentials, and the knob skips them.
  assert(onMenu("WI-FI") && entry(wifiConfigure) == "Configure" && entry(wifiConnect) == "Connect" && entry(wifiNetworks) == "Networks" && entry(wifiClear) == "Clear");
  assert(!dimmed(wifiConfigure) && dimmed(wifiConnect) && !dimmed(wifiNetworks) && dimmed(wifiClear));
  assert(selectedItem() == wifiConfigure && menuHintIs("HOLD: BACK"));
  turn(1);
  assert(selectedItem() == wifiNetworks);
  turn(10);
  assert(selectedItem() == wifiNetworks);
  turn(-10);
  assert(selectedItem() == wifiConfigure);
  press();
  // The setup network password is generated only once.
  assert(WiFi.apOpen && WiFi.apPassword == password && onPanel("SETUP", "Join Wi-Fi\n" + joinText()) && labelIs(2, "HOLD: BACK"));
  hold();
  assert(onMenu("WI-FI") && selectedItem() == wifiConfigure && setupNetworkClosed());
  openMode(Mode::Value);
  assert(onGauge("VALUE"));
}

void testSetupPage() {
  openWifiEntry(wifiConfigure);
  FakeResponse &page = request(HTTP_GET, "/");
  assert(page.code == 200 && page.body.find("action=\"/save\"") != std::string::npos && page.body.find("value=\"MiguelKnobBLE\"") != std::string::npos);
  assert(page.body.find("Enter your network details.") != std::string::npos && page.body.find(WiFi.apPassword) == std::string::npos);
  // Phones probing for a captive portal are sent to the page.
  FakeResponse &probe = request(HTTP_GET, "/generate_204");
  assert(probe.code == 302 && probe.headers["Location"] == "http://192.168.4.1/");

  submit("", "long-enough");
  assert(pageStatus() == "Enter the network name too.");
  submit("HomeNet", "short");
  assert(pageStatus() == "A Wi-Fi password has 8 to 64 characters.");
  submit("", "", "A Bluetooth name of 30 bytes..");
  assert(pageStatus() == "The Bluetooth name has at most 29 bytes.");
  submit("", "");
  assert(pageStatus() == "Nothing to change." && WiFi.beginCount == 0 && fakeNvs["wificreds"]["wifi"].empty());

  // Changing only the Bluetooth name needs no Wi-Fi details; it is trimmed, escaped on the page and applied at once.
  submit("", "", "  Desk <\"Knob\"> & co  ");
  loop();
  assert(pageStatus() == "Bluetooth name saved." && WiFi.beginCount == 0);
  assert(fakeNvs["nvs"]["demo"]["blename"] == "Desk <\"Knob\"> & co");
  assert(fakeBle.scanResponseName == "Desk <\"Knob\"> & co" && fakeBle.gapName == "Desk <\"Knob\"> & co" && fakeBle.advertising);
  assert(request(HTTP_GET, "/").body.find("value=\"Desk &lt;&quot;Knob&quot;&gt; &amp; co\"") != std::string::npos);
  submit("", "", "Desk Knob");
  assert(fakeBle.scanResponseName == "Desk Knob" && onPanel("SETUP", "Join Wi-Fi\n" + joinText()));
}

void testNetworkList() {
  openWifiEntry(wifiConfigure);
  int scans = WiFi.scanStarts;
  loop();
  // Setup starts a scan, and the page asks for the list until it is ready.
  assert(WiFi.scanStarts == scans + 1 && request(HTTP_GET, "/networks").code == 200 && fakeWebServer->response.body.empty());
  WiFi.networks = {{"HomeNet", -40}, {"Cafe \"<Guest>\"", -60}, {"", -30}, {"HomeNet", -70}};
  WiFi.scanOutcome = 4;
  assert(request(HTTP_GET, "/networks").body == "<option value=\"\">Choose a network</option><option value=\"HomeNet\">HomeNet (-40dBm)</option><option value=\"Cafe &quot;&lt;Guest&gt;&quot;\">Cafe &quot;&lt;Guest&gt;&quot; (-60dBm)</option>");
  // Choosing a network fills the name field.
  std::string page = request(HTTP_GET, "/").body;
  assert(page.find("<select id=\"networks\" onchange=\"if(this.value)this.form.ssid.value=this.value\">") != std::string::npos && page.find("name=\"ssid\"") != std::string::npos);

  assert(request(HTTP_POST, "/scan").code == 204);
  loop();
  assert(WiFi.scanStarts == scans + 2 && request(HTTP_GET, "/networks").body.empty());
  WiFi.scanOutcome = 0;
  assert(request(HTTP_GET, "/networks").body == "<option value=\"\">No networks found</option>");

  // Submitting during a scan stops it before connecting, and no scan interrupts the attempt.
  request(HTTP_POST, "/scan");
  loop();
  int stops = WiFi.scanStops;
  submit("HomeNet", "right-password");
  assert(WiFi.scanStops == stops + 1 && WiFi.password == "right-password");
  assert(request(HTTP_GET, "/networks").body == "<option value=\"\">Scan failed</option>");
  scans = WiFi.scanStarts;
  assert(request(HTTP_POST, "/scan").code == 204);
  loop();
  assert(WiFi.scanStarts == scans && WiFi.password == "right-password");
  wait(20000);
  assert(pageStatus() == "HomeNet: Connection failed. Try again.");
  hold();
}

void testFailedAttempts() {
  openWifiEntry(wifiConfigure);
  int attempts = WiFi.beginCount;
  submit("HomeNet", "wrong-password");
  assert(WiFi.beginCount == attempts + 1 && WiFi.ssid == "HomeNet" && WiFi.password == "wrong-password" && WiFi.autoReconnect);
  wait(250);
  assert(pageStatus() == "Connecting to HomeNet..." && onPanel("SETUP", "Connecting to\nHomeNet"));
  WiFi.report(WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT);
  wait(19000);
  assert(onPanel("SETUP", "Connecting to\nHomeNet"));
  wait(1000);
  // The access point stays open, nothing is saved and the attempt's password is dropped.
  assert(WiFi.apOpen && fakeNvs["wificreds"]["wifi"].empty() && WiFi.password.empty() && !WiFi.autoReconnect);
  wait(250);
  assert(onPanel("SETUP", "Check the password\n" + joinText()));
  assert(pageStatus() == "HomeNet: Check the password. Try again.");

  submit("HomeNet", "right-password");
  WiFi.report(WIFI_REASON_NO_AP_FOUND);
  wait(20000);
  assert(pageStatus() == "HomeNet: Network not found. Try again.");

  // A rejected password leaves a failure status behind; the next attempt must still run.
  submit("HomeNet", "rejected-password");
  WiFi.statusValue = WL_CONNECT_FAILED;
  WiFi.report(WIFI_REASON_AUTH_FAIL);
  wait(20000);
  assert(pageStatus() == "HomeNet: Check the password. Try again.");

  // A connection that cannot be saved counts as a failure.
  fakeNvsWritesFail = true;
  submit("HomeNet", "right-password");
  assert(pageStatus() == "Connecting to HomeNet...");
  WiFi.statusValue = WL_CONNECTED;
  loop();
  fakeNvsWritesFail = false;
  assert(pageStatus() == "HomeNet: Could not save. Try again." && WiFi.apOpen && WiFi.status() == WL_DISCONNECTED && !settings.hasWifi());
}

void testAlertClosesSetup() {
  openMode(Mode::Timer);
  turn(-100);
  press();
  openWifiEntry(wifiConfigure);
  assert(WiFi.apOpen);
  wait(10000);
  assert(onGauge("TIME UP") && setupNetworkClosed());
  press();
  assert(onGauge("SET TIMER"));
}

void testSetupSucceeds() {
  openWifiEntry(wifiConfigure);
  submit("HomeNet", "right-password");
  assert(!settings.hasWifi());
  WiFi.statusValue = WL_CONNECTED;
  loop();
  assert(savedWifiIs("HomeNet", "right-password") && WiFi.apOpen);
  assert(pageStatus() == "Connected to HomeNet with address 192.0.2.7. The setup network will now close.");
  assert(Serial.log.find("free heap 256000 bytes, lowest 204800") != std::string::npos);
  wait(250);
  assert(onPanel("SETUP", "Connected\nHomeNet\n192.0.2.7\nClosing setup"));
  wait(10000);
  // The setup network closes, and the station stays connected.
  assert(setupNetworkClosed() && WiFi.status() == WL_CONNECTED && WiFi.password == "right-password");
  wait(250);
  assert(onPanel("SETUP", "Connected\nHomeNet\n192.0.2.7"));
  hold();
  assert(onMenu("WI-FI"));
}

// Opened while connected, the setup page still answers only devices that joined the setup network.
void testOnlyAccessPointAnswered() {
  openWifiEntry(wifiConfigure);
  loop();
  assert(WiFi.status() == WL_CONNECTED && WiFi.apOpen);
  int attempts = WiFi.beginCount;
  int scans = WiFi.scanStarts;
  String name = settings.bluetoothName();
  const std::pair<IPAddress, IPAddress> outsiders[] = {
    {homeHost, stationAddress},
    // lwIP also accepts the access point's address from the home network.
    {homeHost, accessPointAddress},
    // An address in the access point's range that was not leased to a joined device.
    {IPAddress(192, 168, 4, 50), accessPointAddress}
  };
  const std::map<std::string, std::string> change = {{"ssid", "Intruder"}, {"password", "intruder-password"}, {"blename", "Intruder"}};
  for (const auto &[from, to]: outsiders) {
    for (const char *uri: {"/", "/status", "/networks", "/unknown"}) {
      assert(request(HTTP_GET, uri, {}, from, to).code == 0);
    }
    assert(request(HTTP_POST, "/save", change, from, to).code == 0);
    assert(request(HTTP_POST, "/scan", {}, from, to).code == 0);
    loop();
    assert(WiFi.beginCount == attempts && WiFi.scanStarts == scans && WiFi.status() == WL_CONNECTED);
    assert(settings.bluetoothName() == name && savedWifiIs("HomeNet", "right-password"));
  }
  assert(request(HTTP_GET, "/status").code == 200);
  // A device that left the setup network is no longer answered.
  std::vector<FakeStation> joined = WiFi.joined;
  WiFi.joined.clear();
  assert(request(HTTP_GET, "/").code == 0);
  WiFi.joined = joined;
  hold();
  assert(onMenu("WI-FI"));
}

void testConnectDisconnect() {
  assert(entry(wifiConnect) == "Disconnect" && !dimmed(wifiConnect) && !dimmed(wifiClear));
  turn(1);
  press();
  assert(onMenu("WI-FI") && entry(wifiConnect) == "Connect" && menuHintIs("DISCONNECTED"));
  assert(WiFi.status() == WL_DISCONNECTED && WiFi.password.empty() && !WiFi.autoReconnect);
  int attempts = WiFi.beginCount;
  wait(60000);
  assert(WiFi.beginCount == attempts && entry(wifiConnect) == "Connect");

  press();
  assert(WiFi.beginCount == attempts + 1 && WiFi.ssid == "HomeNet" && WiFi.password == "right-password");
  assert(onPanel("WI-FI", "Connecting to\nHomeNet") && fakeTimeZone == "UTC0" && labelIs(2, "PRESS: RETRY\nHOLD: BACK"));
  WiFi.statusValue = WL_NO_SSID_AVAIL;
  wait(250);
  assert(onPanel("WI-FI", "Network not found\nHomeNet"));
  WiFi.statusValue = WL_CONNECTED;
  wait(250);
  assert(onPanel("WI-FI", "Connected\nHomeNet\n192.0.2.7\n-56dBm\nSyncing time") && labelIs(2, "HOLD: BACK"));
  fakeClockSet = true;
  fakeClock.tm_hour = 12;
  fakeClock.tm_min = 34;
  fakeClock.tm_sec = 56;
  wait(250);
  // The time zone name that follows the clock comes from the C library.
  const char *synced = "Connected\nHomeNet\n192.0.2.7\n-56dBm\n12:34:56 ";
  assert(strncmp(lv_label_get_text(child(1)), synced, strlen(synced)) == 0);
  press();
  assert(WiFi.beginCount == attempts + 1);
  WiFi.statusValue = WL_CONNECTION_LOST;
  press();
  assert(WiFi.beginCount == attempts + 2);
  hold();
  assert(onMenu("WI-FI") && entry(wifiConnect) == "Connect" && menuHintIs("HOLD: BACK"));
  // The open menu follows the connection.
  WiFi.statusValue = WL_CONNECTED;
  wait(250);
  assert(entry(wifiConnect) == "Disconnect");
}

void testNetworks() {
  WiFi.networks = {{"HomeNet", -70}, {"", -40}, {"Cafe", -60}, {"HomeNet", -45}, {"A very long network name here", -80}, {"ABCDEFGHIJKLMNO\xC3\xA9PQRS", -81}, {"Net6", -82}, {"Net7", -83}, {"Net8", -84}};
  WiFi.scanStartFailures = 2;
  int scans = WiFi.scanStarts;
  openWifiEntry(wifiNetworks);
  assert(onPanel("NETWORKS", "Scanning") && WiFi.scanStarts == scans);
  wait(250);
  wait(250);
  assert(WiFi.scanStarts == scans + 1 && WiFi.status() == WL_CONNECTED);
  WiFi.scanOutcome = static_cast<int16_t>(WiFi.networks.size());
  wait(250);
  // Each name once with its strongest signal; hidden networks are left out and long names are cut between characters.
  assert(onPanel("NETWORKS", "HomeNet  -45\nCafe  -60\nA very long netw..  -80\nABCDEFGHIJKLMNO..  -81\nNet6  -82\nNet7  -83"));
  turn(5);
  assert(onPanel("NETWORKS", "Cafe  -60\nA very long netw..  -80\nABCDEFGHIJKLMNO..  -81\nNet6  -82\nNet7  -83\nNet8  -84"));
  turn(-5);
  assert(onPanel("NETWORKS", "HomeNet  -45\nCafe  -60\nA very long netw..  -80\nABCDEFGHIJKLMNO..  -81\nNet6  -82\nNet7  -83"));
  press();
  assert(onPanel("NETWORKS", "Scanning") && WiFi.scanStarts == scans + 2);
  WiFi.scanOutcome = 0;
  wait(250);
  assert(onPanel("NETWORKS", "No networks"));
  WiFi.scanStartFailures = 100;
  press();
  for (int i = 0; i < 12; i++) {
    wait(250);
  }
  assert(onPanel("NETWORKS", "Scan failed"));
  WiFi.scanStartFailures = 0;

  // Scanning stops an attempt that has not connected yet, because the scan would fail during it.
  openWifiEntry(wifiConnect);
  openWifiEntry(wifiConnect);
  assert(WiFi.status() != WL_CONNECTED && WiFi.autoReconnect);
  openWifiEntry(wifiNetworks);
  assert(WiFi.password.empty() && !WiFi.autoReconnect);
}

void testClear() {
  int erases = fakeNvsErases;
  openWifiEntry(wifiClear);
  assert(onMenu("WI-FI") && menuHintIs("CLEARED") && selectedItem() == wifiConfigure);
  assert(dimmed(wifiConnect) && dimmed(wifiClear) && entry(wifiConnect) == "Connect");
  assert(fakeNvsErases == erases + 1 && fakeNvs["wificreds"]["wifi"].empty() && !settings.hasWifi() && WiFi.password.empty());
  // The Bluetooth name is not a Wi-Fi credential.
  assert(settings.bluetoothName() == "Desk Knob");
}

void testValueAndBrightness() {
  assert(onGauge("VALUE") && numberIs("0"));
  turn(1);
  assert(value == 1 && numberIs("1") && arcValue() == 1);
  turn(-3);
  assert(value == 0 && numberIs("0"));
  for (int i = 0; i < 5; i++) {
    detent(true);
  }
  loop();
  assert(value == 5 && numberIs("5"));
  press();
  assert(onGauge("BRIGHTNESS") && numberIs("100%"));
  turn(-1);
  assert(brightness == 95 && duty == 13 && numberIs("95%"));
  writeSucceeds = false;
  turn(-1);
  assert(brightness == 95 && duty == 13 && numberIs("95%"));
  writeSucceeds = true;
  turn(-30);
  assert(brightness == 10 && duty == 229);
  for (int i = 0; i < 30; i++) {
    detent(true);
  }
  loop();
  assert(brightness == 100 && duty == 0);
  turn(-2);
  // Each short press acts, including two presses quick enough to be a double click.
  press();
  press();
  assert(onGauge("BRIGHTNESS"));
  press();
  assert(onGauge("VALUE") && value == 5 && brightness == 90);
}

void testMenu() {
  hold();
  assert(onMenu() && selectedItem() == 0);
  hold();
  assert(onMenu() && selectedItem() == 0);
  turn(10);
  assert(selectedItem() == mainMenuCount - 1);
  // A long press inside the menu neither selects nor moves the selection.
  hold();
  assert(onMenu() && selectedItem() == mainMenuCount - 1);
  turn(-10);
  assert(selectedItem() == 0);
  turn(1);
  press();
  assert(onGauge("BRIGHTNESS") && numberIs("90%") && brightness == 90);
}

void testTimer() {
  openMode(Mode::Timer);
  assert(onGauge("SET TIMER") && numberIs("1:00") && arcValue() == 1000);
  turn(-10);
  assert(numberIs("0:10"));
  turn(100);
  assert(numberIs("10:00"));
  turn(-54);
  assert(numberIs("1:00"));
  // The countdown keeps working when millis() wraps around.
  now = UINT32_MAX - 5000;
  press();
  assert(onGauge("RUNNING"));
  wait(10000);
  assert(numberIs("0:50") && arcValue() > 820 && arcValue() < 840);
  turn(5);
  assert(onGauge("RUNNING") && countdown.durationSeconds() == 60);
  press();
  assert(onGauge("PAUSED") && numberIs("0:50"));
  wait(100000);
  assert(numberIs("0:50"));
  press();
  assert(onGauge("RUNNING"));
  openMode(Mode::Value);
  turn(1);
  assert(onGauge("VALUE") && value == 6);
  wait(60000);
  assert(onGauge("TIME UP") && numberIs("0:00") && arcValue() == 1000 && duty == 0);
  wait(500);
  assert(duty == 229);
  wait(500);
  assert(duty == 0);
  turn(3);
  assert(onGauge("TIME UP") && countdown.durationSeconds() == 60);
  press();
  assert(onGauge("SET TIMER") && numberIs("1:00") && duty == 25);
  // Finishing while the menu is open shows the alert; a long press dismisses it and reopens the menu.
  press();
  openMode(Mode::Brightness);
  hold();
  wait(61000);
  assert(onGauge("TIME UP"));
  hold();
  assert(onMenu() && selectedItem() == static_cast<int>(Mode::Timer) && duty == 25);
  press();
  assert(onGauge("SET TIMER"));
  press();
  wait(1000);
  press();
  assert(onGauge("PAUSED"));
  turn(1);
  assert(onGauge("SET TIMER") && numberIs("1:10"));
}

void testInfo() {
  openMode(Mode::Info);
  assert(!onMenu() && labelIs(0, "DEVICE"));
  now = 3723000;
  loop();
  assert(labelIs(1, "ESP32-C3 v0.4\nFlash 4MB\nFree 250KB\nUp 1:02:03"));
  press();
  turn(1);
  assert(labelIs(0, "DEVICE"));
  wait(1000);
  assert(labelIs(1, "ESP32-C3 v0.4\nFlash 4MB\nFree 250KB\nUp 1:02:04"));
  hold();
  assert(onMenu() && selectedItem() == static_cast<int>(Mode::Info));
}

void testBluetoothSecurity() {
  assert(fakeBle.initialized && fakeBle.advertising && fakeBle.serviceUuid == BleControl::serviceUuid && fakeBle.flags == (BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP));
  assert(fakeBle.server.restartsAdvertising && fakeBle.server.service.started);
  // Passkey pairing with this device displaying a new random code each time, started only when a client writes.
  assert(fakeBle.capability == ESP_IO_CAP_OUT && fakeBle.mitm && fakeBle.secureConnections);
  assert(!fakeBle.staticPasskey && fakeBle.regenerates && !fakeBle.forceAuthentication && fakeBle.securityCallbacks != nullptr);
  assert(fakeBle.server.service.characteristics.size() == 2);
  uint32_t protectedWrite = BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_ENC | BLECharacteristic::PROPERTY_WRITE_AUTHEN;
  uint32_t unprotected = BLECharacteristic::PROPERTY_WRITE_NR | BLECharacteristic::PROPERTY_READ_ENC | BLECharacteristic::PROPERTY_READ_AUTHEN;
  for (const BLECharacteristic &characteristic: fakeBle.server.service.characteristics) {
    assert((characteristic.properties & protectedWrite) == protectedWrite);
    assert((characteristic.properties & unprotected) == 0);
  }
}

void testPairingCode() {
  assert(!pairingShown());
  fakeBle.securityCallbacks->onPassKeyNotify(42);
  loop();
  assert(pairingShown() && strcmp(lv_label_get_text(pairingBox()), "PAIRING CODE\n000042") == 0);
  ble_gap_conn_desc connection = {};
  fakeBle.securityCallbacks->onAuthenticationComplete(&connection, 0);
  loop();
  assert(!pairingShown());
  fakeBle.securityCallbacks->onPassKeyNotify(123456);
  loop();
  assert(pairingShown());
  fakeBle.server.callbacks->onDisconnect(&fakeBle.server);
  loop();
  assert(!pairingShown());
}

void testBluetooth() {
  testBluetoothSecurity();
  testPairingCode();
  BLECharacteristic &valueData = fakeBle.server.service.characteristics[0];
  BLECharacteristic &brightnessData = fakeBle.server.service.characteristics[1];
  assert(valueData.uuid == BleControl::valueUuid && brightnessData.uuid == BleControl::brightnessUuid);
  openMode(Mode::Bluetooth);
  assert(onPanel("BLUETOOTH", "Advertising\nDesk Knob"));
  BLEServerCallbacks *server = fakeBle.server.callbacks;
  server->onConnect(&fakeBle.server);
  wait(250);
  assert(onPanel("BLUETOOTH", "Connected\nDesk Knob"));
  server->onDisconnect(&fakeBle.server);
  wait(250);
  assert(onPanel("BLUETOOTH", "Advertising\nDesk Knob"));

  openMode(Mode::Value);
  int notified = valueData.notifications;
  turn(1);
  assert(valueData.stored == std::vector<uint8_t>{static_cast<uint8_t>(value)} && valueData.notifications == notified + 1);
  loop();
  assert(valueData.notifications == notified + 1);
  valueData.write({42});
  loop();
  assert(value == 42 && numberIs("42") && valueData.stored == std::vector<uint8_t>{42});
  valueData.write({200});
  loop();
  assert(value == 100 && numberIs("100") && valueData.stored == std::vector<uint8_t>{100});
  // Writes that are not exactly one byte are ignored and the stored number is restored.
  valueData.write({1, 2});
  loop();
  assert(value == 100 && valueData.stored == std::vector<uint8_t>{100});
  valueData.write({});
  loop();
  assert(value == 100 && valueData.stored == std::vector<uint8_t>{100});
  brightnessData.write({5});
  loop();
  assert(brightness == 10 && duty == 229 && brightnessData.stored == std::vector<uint8_t>{10});
  brightnessData.write({80});
  loop();
  assert(brightness == 80 && duty == 51);
  hold();
  valueData.write({7});
  loop();
  assert(onMenu() && value == 7);
  press();
  assert(onGauge("VALUE") && numberIs("7"));

  // A write during the timer alert must not stop the blinking; dismissing applies it.
  openMode(Mode::Timer);
  turn(-100);
  press();
  wait(10000);
  assert(onGauge("TIME UP") && duty == 0);
  brightnessData.write({40});
  loop();
  assert(brightness == 40 && duty == 0 && brightnessData.stored == std::vector<uint8_t>{40});
  press();
  assert(duty == 153);
}

// With saved credentials, boot connects in the background without opening the setup network.
void testBootWithCredentials() {
  assert(onGauge("VALUE") && !WiFi.apOpen && !fakeWebServer->running);
  assert(WiFi.beginCount == 1 && WiFi.ssid == "HomeNet" && WiFi.password == "right-password" && !WiFi.persistentAtStart);
  assert(fakeBle.name == "MiguelKnobBLE" && fakeBle.scanResponseName == "MiguelKnobBLE" && fakeBle.advertising);
  turn(3);
  assert(value == 3 && numberIs("3"));
  // A failed attempt keeps retrying in the background and does not fall back to setup.
  WiFi.report(WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT);
  wait(60000);
  assert(onGauge("VALUE") && !WiFi.apOpen && WiFi.autoReconnect && WiFi.beginCount == 1);
  openMode(Mode::Wifi);
  assert(onMenu("WI-FI") && entry(wifiConnect) == "Connect" && !dimmed(wifiConnect) && !dimmed(wifiClear));
  turn(1);
  press();
  assert(onPanel("WI-FI", "Connecting to\nHomeNet") && WiFi.beginCount == 2);
  WiFi.report(WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT);
  wait(250);
  assert(onPanel("WI-FI", "Connecting to\nHomeNet\nCheck the password"));
  WiFi.statusValue = WL_CONNECTED;
  hold();
  assert(onMenu("WI-FI") && entry(wifiConnect) == "Disconnect");
}

int main(int argc, char **argv) {
  bool savedCredentials = argc > 1 && strcmp(argv[1], "saved") == 0;
  if (savedCredentials) {
    fakeNvs["wificreds"]["wifi"] = {{"ssid", "HomeNet"}, {"password", "right-password"}};
  } else {
    // A credential partition without free pages is erased and used again.
    fakeNvsInitResults = {ESP_ERR_NVS_NO_FREE_PAGES};
  }
  // A phone on the setup network.
  WiFi.joined = {{2, phone}};
  testInitializationFailures();
  setup();
  assert(duty == 0);
  assert(!board.setBacklightBrightness(-1));
  assert(!board.setBacklightBrightness(101));
  assert(duty == 0);
  wait(100);
  int drawn = 0;
  for (uint16_t pixel: framebuffer) {
    drawn += pixel != 0;
  }
  assert(drawn > 1000);
  if (savedCredentials) {
    testBootWithCredentials();
    return 0;
  }
  assert(fakeNvsErases == 1);
  testBootSetup();
  testLeaveBootSetup();
  testValueAndBrightness();
  testMenu();
  testTimer();
  testInfo();
  testSetupPage();
  testNetworkList();
  testFailedAttempts();
  testAlertClosesSetup();
  testSetupSucceeds();
  testOnlyAccessPointAnswered();
  testConnectDisconnect();
  testNetworks();
  testClear();
  testBluetooth();
  lv_mem_monitor_t memory;
  lv_mem_monitor(&memory);
  printf("LVGL pool: %u of %u bytes used at peak\n", static_cast<unsigned>(memory.max_used), static_cast<unsigned>(memory.total_size));
}
