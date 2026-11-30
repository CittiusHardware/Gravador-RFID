#pragma once

#include <Arduino.h>
#include <Wire.h>
#include "BoardConfig.h"
#include "MenuController.h"

namespace lcddisplay {

class LcdDisplay {
 public:
  LcdDisplay(uint8_t address7Bit, const com8::LcdExpanderMapping &mapping);

  // Wire.begin() deve ser chamado antes deste metodo.
  // Este modulo nao reinicializa o barramento.
  bool begin();
  bool render(const menucontroller::MenuController &menu);
  bool renderStatus(const char *line0, const char *line1,
                    const char *line2, const char *line3);
  bool renderReadOperation(const char *cardName, const char *code);
  bool renderWriteOperation(const menucontroller::MenuController &menu,
                            const char *status);
  bool setBacklight(bool enabled);
  bool ready() const;

 private:
  uint8_t address7Bit_;
  com8::LcdExpanderMapping mapping_;
  bool backlightEnabled_;
  bool ready_;
  bool rowCached_[com8::kLcdRows];
  char cachedLines_[com8::kLcdRows][com8::kLcdColumns + 1];

  uint8_t composePort(uint8_t nibble, bool rs, bool enable) const;
  bool sendExpanderBytes(const uint8_t *bytes, uint8_t length);
  bool writeNibble(uint8_t nibble, bool rs);
  bool writeLcdByte(uint8_t value, bool rs);
  bool sendCommand(uint8_t command);
  bool writeLine(uint8_t row, const char *line);
  bool updateFrame(const char frame[com8::kLcdRows][com8::kLcdColumns + 1]);
};

}  // namespace lcddisplay


