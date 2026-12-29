#pragma once

#include <cstdint>
#include <cstdio>

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int INPUT_PULLUP = 2;
constexpr int CHANGE = 3;

#define ARDUINO_ISR_ATTR
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))

struct FakeSerial {
  void begin(int) {
  }

  void println(const char *) {
  }
};

struct FakeEsp {
  const char *getChipModel() {
    return "ESP32-C3";
  }

  uint16_t getChipRevision() {
    return 4;
  }

  uint32_t getFlashChipSize() {
    return 4 * 1024 * 1024;
  }

  uint32_t getFreeHeap() {
    return 250 * 1024;
  }
};

extern FakeSerial Serial;
extern FakeEsp ESP;
void pinMode(int pin, int mode);
int digitalRead(int pin);
uint32_t millis();
void delay(uint32_t duration);
bool ledcAttach(uint8_t pin, uint32_t frequency, uint8_t resolution);
bool ledcWrite(uint8_t pin, uint32_t duty);
void attachInterruptArg(uint8_t pin, void (*handler)(void *), void *argument, int mode);
void noInterrupts();
void interrupts();
