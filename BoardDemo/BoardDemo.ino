#include <lvgl.h>
#include "Board.h"
#include "Countdown.h"
#include "LvglDisplay.h"
#include "Ui.h"

// Menu entries are in this order.
enum class Mode: uint8_t {
  Value,
  Brightness,
  Timer,
  Info
};

constexpr int brightnessStep = 5;
constexpr int minimumBrightness = 10;
constexpr int timerStepSeconds = 10;
constexpr int minimumTimerSeconds = 10;
constexpr int maximumTimerSeconds = 600;
constexpr int defaultTimerSeconds = 60;
constexpr uint32_t alertBlinkMs = 500;
constexpr uint32_t infoRefreshMs = 1000;

Board board;
Ui ui;
Countdown countdown;
Mode mode = Mode::Value;
bool menuOpen = false;
int menuSelection = 0;
int value = 0;
int brightness = 100;
uint32_t alertStartedAt = 0;
bool alertBright = false;
uint32_t infoShownAt = 0;

void setBacklight(int percent) {
  if (!board.setBacklightBrightness(percent)) {
    Serial.println("Backlight PWM write failed");
  }
}

void showContent() {
  char text[96];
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
    case Mode::Info: {
      infoShownAt = millis();
      unsigned uptime = infoShownAt / 1000;
      unsigned revision = ESP.getChipRevision();
      snprintf(text, sizeof(text), "%s v%u.%u\nFlash %uMB\nFree %uKB\nUp %u:%02u:%02u", ESP.getChipModel(), revision / 100, revision % 100, static_cast<unsigned>(ESP.getFlashChipSize() / 1048576), static_cast<unsigned>(ESP.getFreeHeap() / 1024), uptime / 3600, uptime / 60 % 60, uptime % 60);
      ui.showInfo(text);
      break;
    }
  }
}

void showScreen() {
  if (menuOpen) {
    ui.showMenu(menuSelection);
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
  menuSelection = static_cast<int>(mode);
  showScreen();
}

void handleMenu(int steps, bool shortPress) {
  if (steps != 0) {
    menuSelection = constrain(menuSelection + steps, 0, Ui::menuItemCount - 1);
    showScreen();
  }
  if (shortPress) {
    menuOpen = false;
    mode = static_cast<Mode>(menuSelection);
    showScreen();
  }
}

void adjust(int steps) {
  if (mode == Mode::Value) {
    value = constrain(value + steps, 0, 100);
  } else {
    int next = constrain(brightness + steps * brightnessStep, minimumBrightness, 100);
    if (next != brightness) {
      if (board.setBacklightBrightness(next)) {
        brightness = next;
      } else {
        Serial.println("Backlight PWM write failed");
      }
    }
  }
  showContent();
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
    case Mode::Info:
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
  showScreen();
}

void loop() {
  uint32_t now = millis();
  int steps = board.readEncoder();
  ButtonEvent event = board.readButton();
  // Press actions run on release so that a long press does not trigger them. DoubleClick is the second of two quick short presses.
  bool shortPress = event == ButtonEvent::Click || event == ButtonEvent::DoubleClick;
  if (countdown.update(now)) {
    startAlert(now);
  }
  if (event == ButtonEvent::LongPress && !menuOpen) {
    openMenu();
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
  if (!menuOpen) {
    if (mode == Mode::Timer && countdown.state() == Countdown::State::Running) {
      showContent();
    } else if (mode == Mode::Info && now - infoShownAt >= infoRefreshMs) {
      showContent();
    }
  }
  lv_timer_handler();
  delay(1);
}
