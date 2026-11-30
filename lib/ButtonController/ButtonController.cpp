#include "ButtonController.h"

namespace buttons {

ButtonController::ButtonController(unsigned long debounceMs)
    : debounceMs_(debounceMs) {
  states_[0] = {com8::kButtonUpPin, false, false, 0};
  states_[1] = {com8::kButtonDownPin, false, false, 0};
  states_[2] = {com8::kButtonEnterPin, false, false, 0};
  states_[3] = {com8::kButtonBackPin, false, false, 0};
}

void ButtonController::begin() {
  const unsigned long now = millis();
  for (uint8_t i = 0; i < 4; ++i) {
    pinMode(states_[i].pin, com8::kButtonInputMode);
    const bool pressed = digitalRead(states_[i].pin) == com8::kButtonActiveLevel;
    states_[i].rawPressed = pressed;
    states_[i].stablePressed = pressed;
    states_[i].rawChangedAt = now;
  }
}

ButtonEvents ButtonController::poll() {
  ButtonEvents events = {};
  const unsigned long now = millis();

  for (uint8_t i = 0; i < 4; ++i) {
    const bool pressed = digitalRead(states_[i].pin) == com8::kButtonActiveLevel;
    if (pressed != states_[i].rawPressed) {
      states_[i].rawPressed = pressed;
      states_[i].rawChangedAt = now;
    }

    if (states_[i].rawPressed != states_[i].stablePressed &&
        now - states_[i].rawChangedAt >= debounceMs_) {
      states_[i].stablePressed = states_[i].rawPressed;
      if (states_[i].stablePressed) {
        switch (i) {
          case 0: events.up = true; break;
          case 1: events.down = true; break;
          case 2: events.enter = true; break;
          case 3: events.back = true; break;
        }
      }
    }
  }

  return events;
}

}  // namespace buttons
