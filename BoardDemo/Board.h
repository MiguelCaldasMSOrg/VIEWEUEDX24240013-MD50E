#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "Inputs.h"

namespace BoardPins {
  constexpr int displayClock = 1;
  constexpr int displayData = 0;
  constexpr int displaySelect = 10;
  constexpr int displayCommand = 4;
  constexpr int displayReset = 2;
  constexpr int displayTearing = 5;
  constexpr int displayBacklight = 8;
  constexpr int encoderA = 7;
  constexpr int encoderB = 6;
  constexpr int button = 9;
}

namespace BoardColors {
  constexpr uint16_t black = 0x0000;
  constexpr uint16_t white = 0xffff;
  constexpr uint16_t cyan = 0x07ff;
  constexpr uint16_t green = 0x07e0;
  constexpr uint16_t yellow = 0xffe0;
}

class Board {
public:
  bool begin() {
    if (!ledcAttach(BoardPins::displayBacklight, 5000, 8)) {
      Serial.println("Backlight PWM initialization failed");
      return false;
    }
    if (!setBacklightBrightness(0)) {
      Serial.println("Backlight PWM write failed");
      return false;
    }
    pinMode(BoardPins::encoderA, INPUT_PULLUP);
    pinMode(BoardPins::encoderB, INPUT_PULLUP);
    pinMode(BoardPins::button, INPUT_PULLUP);
    button_.begin(digitalRead(BoardPins::button) == LOW, millis());
    if (!display_.begin(40000000)) {
      Serial.println("Display initialization failed");
      return false;
    }
    display_.fillScreen(BoardColors::black);
    if (!setBacklightBrightness(100)) {
      Serial.println("Backlight PWM write failed");
      return false;
    }
    // Interrupts keep counting turns while the display is being redrawn.
    encoder_.begin(digitalRead(BoardPins::encoderA), digitalRead(BoardPins::encoderB));
    attachInterruptArg(BoardPins::encoderA, onEncoderChange, this, CHANGE);
    attachInterruptArg(BoardPins::encoderB, onEncoderChange, this, CHANGE);
    return true;
  }

  // Net detents turned since the previous call; the sign gives the direction.
  int readEncoder() {
    noInterrupts();
    int steps = encoderSteps_;
    encoderSteps_ = 0;
    interrupts();
    return steps;
  }

  ButtonEvent readButton() {
    return button_.update(digitalRead(BoardPins::button) == LOW, millis());
  }

  Arduino_GFX &display() {
    return display_;
  }

  bool setBacklightBrightness(int percent) {
    if (percent < 0 || percent > 100) {
      return false;
    }
    // Active-low: GPIO8 drives the gate of a high-side P-channel MOSFET.
    return ledcWrite(BoardPins::displayBacklight, 255 - (percent * 255 + 50) / 100);
  }

private:
  static void ARDUINO_ISR_ATTR onEncoderChange(void *context) {
    Board *board = static_cast<Board *>(context);
    int step = board->encoder_.update(digitalRead(BoardPins::encoderA), digitalRead(BoardPins::encoderB));
    board->encoderSteps_ = board->encoderSteps_ + step;
  }

  volatile int encoderSteps_ = 0;
  Arduino_ESP32SPI bus_{BoardPins::displayCommand, BoardPins::displaySelect, BoardPins::displayClock, BoardPins::displayData, GFX_NOT_DEFINED};
  Arduino_GC9A01 display_{&bus_, BoardPins::displayReset, 0, true};
  Encoder encoder_;
  Button button_;
};
