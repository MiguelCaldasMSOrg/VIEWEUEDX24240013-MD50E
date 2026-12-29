#pragma once

#include <stdint.h>

class Encoder {
public:
  void begin(bool a, bool b) {
    previous_ = (a << 1) | b;
    movement_ = 0;
  }

  int update(bool a, bool b) {
    static const int8_t transitions[] = {0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0};
    uint8_t current = (a << 1) | b;
    if ((previous_ ^ current) == 3) {
      movement_ = 0;
    } else {
      movement_ += transitions[(previous_ << 2) | current];
    }
    previous_ = current;
    if (movement_ >= 4) {
      movement_ = 0;
      return 1;
    }
    if (movement_ <= -4) {
      movement_ = 0;
      return -1;
    }
    return 0;
  }

private:
  uint8_t previous_ = 0;
  int8_t movement_ = 0;
};

// Press: every press. Click: release of a short press. DoubleClick: replaces Click when a second short press follows quickly. LongPress: once while held.
enum class ButtonEvent: uint8_t {
  None,
  Press,
  Click,
  DoubleClick,
  LongPress
};

class Button {
public:
  void begin(bool pressed, uint32_t now) {
    raw_ = pressed;
    stable_ = pressed;
    changedAt_ = now;
    // A press that started before begin() produces no events.
    longReported_ = pressed;
    clickPending_ = false;
    secondPress_ = false;
  }

  ButtonEvent update(bool pressed, uint32_t now) {
    if (pressed != raw_) {
      raw_ = pressed;
      changedAt_ = now;
    }
    if (raw_ != stable_ && static_cast<uint32_t>(now - changedAt_) >= debounceMs_) {
      stable_ = raw_;
      if (stable_) {
        pressedAt_ = now;
        longReported_ = false;
        secondPress_ = clickPending_ && static_cast<uint32_t>(now - releasedAt_) <= doubleClickMs_;
        clickPending_ = false;
        return ButtonEvent::Press;
      }
      if (longReported_) {
        return ButtonEvent::None;
      }
      releasedAt_ = now;
      clickPending_ = !secondPress_;
      return secondPress_ ? ButtonEvent::DoubleClick : ButtonEvent::Click;
    }
    if (stable_ && raw_ && !longReported_ && static_cast<uint32_t>(now - pressedAt_) >= longPressMs_) {
      longReported_ = true;
      return ButtonEvent::LongPress;
    }
    return ButtonEvent::None;
  }

private:
  static constexpr uint32_t debounceMs_ = 30;
  static constexpr uint32_t doubleClickMs_ = 400;
  static constexpr uint32_t longPressMs_ = 800;
  uint32_t changedAt_ = 0;
  uint32_t pressedAt_ = 0;
  uint32_t releasedAt_ = 0;
  bool raw_ = false;
  bool stable_ = false;
  bool longReported_ = false;
  bool clickPending_ = false;
  bool secondPress_ = false;
};
