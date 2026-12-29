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

bool onMenu() {
  return !lv_obj_check_type(child(0), &lv_arc_class) && labelIs(0, "MENU");
}

int selectedItem() {
  for (int i = 0; i < Ui::menuItemCount; i++) {
    if (lv_obj_has_state(child(i + 1), LV_STATE_CHECKED)) {
      return i;
    }
  }
  return -1;
}

void openMode(Mode target) {
  hold();
  assert(onMenu());
  turn(static_cast<int>(target) - selectedItem());
  press();
  assert(!onMenu());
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
  assert(selectedItem() == Ui::menuItemCount - 1);
  // A long press inside the menu neither selects nor moves the selection.
  hold();
  assert(onMenu() && selectedItem() == Ui::menuItemCount - 1);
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

int main() {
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
  testValueAndBrightness();
  testMenu();
  testTimer();
  testInfo();
  lv_mem_monitor_t memory;
  lv_mem_monitor(&memory);
  printf("LVGL pool: %u of %u bytes used at peak\n", static_cast<unsigned>(memory.max_used), static_cast<unsigned>(memory.total_size));
}
