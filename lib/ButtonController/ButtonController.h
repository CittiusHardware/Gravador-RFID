#pragma once

#include <Arduino.h>
#include "BoardConfig.h"

namespace buttons {

struct ButtonEvents {
  bool up;
  bool down;
  bool enter;
  bool back;
};

class ButtonController {
 public:
  explicit ButtonController(unsigned long debounceMs = com8::kButtonDebounceMs);
  void begin();
  ButtonEvents poll();

 private:
  struct ButtonState {
    uint8_t pin;
    bool rawPressed;
    bool stablePressed;
    unsigned long rawChangedAt;
  };

  ButtonState states_[4];
  unsigned long debounceMs_;
};

}  // namespace buttons
