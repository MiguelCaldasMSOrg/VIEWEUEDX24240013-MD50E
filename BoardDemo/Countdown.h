#pragma once

#include <stdint.h>

// Countdown driven by a millisecond clock that may wrap around.
class Countdown {
public:
  enum class State: uint8_t {
    Idle,
    Running,
    Paused,
    Done
  };

  void set(uint32_t seconds) {
    durationMs_ = seconds * 1000;
    remainingMs_ = durationMs_;
    state_ = State::Idle;
  }

  // Starts, pauses or resumes. A finished countdown stays finished until set() is called.
  void toggle(uint32_t now) {
    if (state_ == State::Running) {
      remainingMs_ = remainingMs(now);
      state_ = State::Paused;
    } else if (state_ != State::Done) {
      startedAt_ = now;
      state_ = State::Running;
    }
  }

  // Returns true once, when a running countdown reaches zero.
  bool update(uint32_t now) {
    if (state_ != State::Running || remainingMs(now) != 0) {
      return false;
    }
    remainingMs_ = 0;
    state_ = State::Done;
    return true;
  }

  uint32_t remainingMs(uint32_t now) const {
    if (state_ != State::Running) {
      return remainingMs_;
    }
    uint32_t elapsed = now - startedAt_;
    return elapsed >= remainingMs_ ? 0 : remainingMs_ - elapsed;
  }

  uint32_t durationSeconds() const {
    return durationMs_ / 1000;
  }

  State state() const {
    return state_;
  }

private:
  uint32_t durationMs_ = 0;
  uint32_t remainingMs_ = 0;
  uint32_t startedAt_ = 0;
  State state_ = State::Idle;
};
