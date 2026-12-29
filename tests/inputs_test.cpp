#include <cassert>
#include <cstdint>
#include "../BoardDemo/Inputs.h"

// Debounced press held for the given time; returns the release event.
ButtonEvent press(Button &button, uint32_t start, uint32_t duration) {
  button.update(true, start);
  assert(button.update(true, start + 30) == ButtonEvent::Press);
  button.update(false, start + duration);
  return button.update(false, start + duration + 30);
}

int main() {
  Encoder encoder;
  encoder.begin(true, true);
  assert(encoder.update(true, false) == 0);
  assert(encoder.update(false, false) == 0);
  assert(encoder.update(false, true) == 0);
  assert(encoder.update(true, true) == 1);
  assert(encoder.update(false, true) == 0);
  assert(encoder.update(false, false) == 0);
  assert(encoder.update(true, false) == 0);
  assert(encoder.update(true, true) == -1);
  assert(encoder.update(true, false) == 0);
  assert(encoder.update(true, true) == 0);
  assert(encoder.update(false, false) == 0);
  assert(encoder.update(true, true) == 0);

  Button button;
  button.begin(false, 0);
  assert(button.update(true, 1) == ButtonEvent::None);
  assert(button.update(false, 10) == ButtonEvent::None);
  assert(button.update(true, 15) == ButtonEvent::None);
  assert(button.update(true, 44) == ButtonEvent::None);
  assert(button.update(true, 45) == ButtonEvent::Press);
  assert(button.update(true, 100) == ButtonEvent::None);
  assert(button.update(false, 110) == ButtonEvent::None);
  assert(button.update(false, 140) == ButtonEvent::Click);
  assert(button.update(true, UINT32_MAX - 10) == ButtonEvent::None);
  assert(button.update(true, 19) == ButtonEvent::Press);

  // Second short press within the window is a double-click; a third starts over.
  button.begin(false, 1000);
  assert(press(button, 1000, 100) == ButtonEvent::Click);
  assert(press(button, 1300, 100) == ButtonEvent::DoubleClick);
  assert(press(button, 1600, 100) == ButtonEvent::Click);
  assert(press(button, 2500, 100) == ButtonEvent::Click);

  // Long press fires once, gives no click, and cannot complete a double-click.
  button.begin(false, 3000);
  assert(press(button, 3000, 100) == ButtonEvent::Click);
  assert(button.update(true, 3200) == ButtonEvent::None);
  assert(button.update(true, 3230) == ButtonEvent::Press);
  assert(button.update(true, 4029) == ButtonEvent::None);
  assert(button.update(true, 4030) == ButtonEvent::LongPress);
  assert(button.update(true, 6000) == ButtonEvent::None);
  assert(button.update(false, 6000) == ButtonEvent::None);
  assert(button.update(false, 6030) == ButtonEvent::None);
  assert(press(button, 6100, 100) == ButtonEvent::Click);

  // A release still being debounced must not turn into a long press.
  button.begin(false, 7000);
  assert(button.update(true, 7000) == ButtonEvent::None);
  assert(button.update(true, 7030) == ButtonEvent::Press);
  assert(button.update(false, 7820) == ButtonEvent::None);
  assert(button.update(false, 7840) == ButtonEvent::None);
  assert(button.update(false, 7850) == ButtonEvent::Click);

  // Held since startup: no events.
  button.begin(true, 8000);
  assert(button.update(true, 9000) == ButtonEvent::None);
  assert(button.update(false, 9000) == ButtonEvent::None);
  assert(button.update(false, 9030) == ButtonEvent::None);
}
