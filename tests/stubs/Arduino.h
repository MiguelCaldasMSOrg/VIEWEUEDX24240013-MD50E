#pragma once

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

using std::max;

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int INPUT_PULLUP = 2;
constexpr int CHANGE = 3;

#define ARDUINO_ISR_ATTR
#define F(text) (text)
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))

// A small stand-in for Arduino's String.
class String: public std::string {
public:
  String() = default;

  String(const char *text): std::string(text) {
  }

  String(const std::string &text): std::string(text) {
  }

  String(int number): std::string(std::to_string(number)) {
  }

  void trim() {
    erase(0, find_first_not_of(" \t\r\n"));
    erase(find_last_not_of(" \t\r\n") + 1);
  }
};

struct FakeSerial {
  std::string log;

  void begin(int) {
  }

  void println(const char *) {
  }

  __attribute__((format(printf, 2, 3))) void printf(const char *format, ...) {
    char line[128];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    log += line;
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

  uint32_t getMinFreeHeap() {
    return 200 * 1024;
  }
};

extern FakeSerial Serial;
extern FakeEsp ESP;

// Network time, set by tests.
inline bool fakeClockSet = false;
inline tm fakeClock = {};
inline std::string fakeTimeZone;

inline void configTzTime(const char *timeZone, const char *, const char *) {
  fakeTimeZone = timeZone;
}

inline bool getLocalTime(tm *info, uint32_t) {
  if (fakeClockSet) {
    *info = fakeClock;
  }
  return fakeClockSet;
}

void pinMode(int pin, int mode);
int digitalRead(int pin);
uint32_t millis();
void delay(uint32_t duration);
bool ledcAttach(uint8_t pin, uint32_t frequency, uint8_t resolution);
bool ledcWrite(uint8_t pin, uint32_t duty);
void attachInterruptArg(uint8_t pin, void (*handler)(void *), void *argument, int mode);
void noInterrupts();
void interrupts();
