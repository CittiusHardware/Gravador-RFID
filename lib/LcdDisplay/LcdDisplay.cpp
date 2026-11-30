#include "LcdDisplay.h"

#include "KitCatalog.h"

#include <avr/pgmspace.h>

namespace lcddisplay {
namespace {

const uint8_t kRowOffsets[com8::kLcdRows] PROGMEM = {0x00, 0x40, 0x14, 0x54};
constexpr uint8_t kWireBufferSize = 32;
constexpr uint8_t kCharactersPerTransfer = kWireBufferSize / 6;

typedef char DisplayFrame[com8::kLcdRows][com8::kLcdColumns + 1];

char transliterateUtf8Pair(uint8_t second) {
  if (second >= 0x80 && second <= 0x85) return 'A';
  if (second == 0x87) return 'C';
  if (second >= 0x88 && second <= 0x8B) return 'E';
  if (second >= 0x8C && second <= 0x8F) return 'I';
  if (second == 0x91) return 'N';
  if (second >= 0x92 && second <= 0x96) return 'O';
  if (second >= 0x99 && second <= 0x9C) return 'U';
  if (second == 0x9D) return 'Y';
  if (second >= 0xA0 && second <= 0xA5) return 'a';
  if (second == 0xA7) return 'c';
  if (second >= 0xA8 && second <= 0xAB) return 'e';
  if (second >= 0xAC && second <= 0xAF) return 'i';
  if (second == 0xB1) return 'n';
  if (second >= 0xB2 && second <= 0xB6) return 'o';
  if (second >= 0xB9 && second <= 0xBC) return 'u';
  if (second == 0xBD || second == 0xBF) return 'y';
  return '?';
}

void toDisplayAscii(const char *source, char *destination, size_t capacity) {
  if (destination == nullptr || capacity == 0) return;
  size_t out = 0;
  if (source != nullptr) {
    for (size_t in = 0; source[in] != '\0' && out + 1 < capacity; ++in) {
      const uint8_t value = static_cast<uint8_t>(source[in]);
      if (value < 0x80) {
        destination[out++] = static_cast<char>(value);
      } else if (value == 0xC3 && source[in + 1] != '\0') {
        destination[out++] = transliterateUtf8Pair(
            static_cast<uint8_t>(source[++in]));
      } else {
        destination[out++] = '?';
      }
    }
  }
  destination[out] = '\0';
}

void clearFrame(DisplayFrame &frame) {
  for (uint8_t row = 0; row < com8::kLcdRows; ++row) {
    for (uint8_t column = 0; column < com8::kLcdColumns; ++column) {
      frame[row][column] = ' ';
    }
    frame[row][com8::kLcdColumns] = '\0';
  }
}

void putText(DisplayFrame &frame, uint8_t row, uint8_t column,
             const char *text, uint8_t maximum = com8::kLcdColumns) {
  if (row >= com8::kLcdRows || column >= com8::kLcdColumns || text == nullptr) {
    return;
  }
  uint8_t written = 0;
  while (written < maximum && column + written < com8::kLcdColumns &&
         text[written] != '\0') {
    frame[row][column + written] = text[written];
    ++written;
  }
}

void putNormalized(DisplayFrame &frame, uint8_t row, uint8_t column,
                   const char *text, uint8_t maximum) {
  char normalized[40];
  toDisplayAscii(text, normalized, sizeof(normalized));
  putText(frame, row, column, normalized, maximum);
}

void putCenteredNormalized(DisplayFrame &frame, uint8_t row,
                           const char *text) {
  char normalized[40];
  toDisplayAscii(text, normalized, sizeof(normalized));
  uint8_t length = 0;
  while (length < com8::kLcdColumns && normalized[length] != '\0') ++length;
  const uint8_t column = static_cast<uint8_t>(
      (com8::kLcdColumns - length) / 2);
  putText(frame, row, column, normalized, length);
}
void putNumber(DisplayFrame &frame, uint8_t row, uint8_t column,
               uint8_t value) {
  if (value >= 100) {
    frame[row][column++] = static_cast<char>('0' + value / 100);
    value %= 100;
    frame[row][column++] = static_cast<char>('0' + value / 10);
    frame[row][column] = static_cast<char>('0' + value % 10);
  } else if (value >= 10) {
    frame[row][column++] = static_cast<char>('0' + value / 10);
    frame[row][column] = static_cast<char>('0' + value % 10);
  } else {
    frame[row][column] = static_cast<char>('0' + value);
  }
}

bool sameLine(const char *left, const char *right) {
  for (uint8_t i = 0; i <= com8::kLcdColumns; ++i) {
    if (left[i] != right[i]) return false;
  }
  return true;
}

}  // namespace

LcdDisplay::LcdDisplay(uint8_t address7Bit,
                       const com8::LcdExpanderMapping &mapping)
    : address7Bit_(address7Bit), mapping_(mapping), backlightEnabled_(true),
      ready_(false), rowCached_{} {
  for (uint8_t row = 0; row < com8::kLcdRows; ++row) {
    cachedLines_[row][0] = '\0';
  }
}

uint8_t LcdDisplay::composePort(uint8_t nibble, bool rs, bool enable) const {
  uint8_t port = 0;
  if (rs) port |= static_cast<uint8_t>(1U << mapping_.rs);
  // RW permanece LOW: o driver so escreve e nao le o busy flag.
  if (backlightEnabled_ == mapping_.backlightActiveHigh) {
    port |= static_cast<uint8_t>(1U << mapping_.backlight);
  }
  if (enable) port |= static_cast<uint8_t>(1U << mapping_.enable);
  if (nibble & 0x01) port |= static_cast<uint8_t>(1U << mapping_.data4);
  if (nibble & 0x02) port |= static_cast<uint8_t>(1U << mapping_.data5);
  if (nibble & 0x04) port |= static_cast<uint8_t>(1U << mapping_.data6);
  if (nibble & 0x08) port |= static_cast<uint8_t>(1U << mapping_.data7);
  return port;
}

bool LcdDisplay::sendExpanderBytes(const uint8_t *bytes, uint8_t length) {
  if (address7Bit_ > 0x7F || bytes == nullptr || length == 0 ||
      length > kWireBufferSize) {
    return false;
  }
  Wire.beginTransmission(address7Bit_);
  const size_t accepted = Wire.write(bytes, length);
  const uint8_t status = Wire.endTransmission();
  return accepted == length && status == 0;
}

bool LcdDisplay::writeNibble(uint8_t nibble, bool rs) {
  const uint8_t base = composePort(nibble & 0x0F, rs, false);
  const uint8_t enable = static_cast<uint8_t>(1U << mapping_.enable);
  const uint8_t pulse[3] = {base, static_cast<uint8_t>(base | enable), base};
  return sendExpanderBytes(pulse, sizeof(pulse));
}

bool LcdDisplay::writeLcdByte(uint8_t value, bool rs) {
  const uint8_t enable = static_cast<uint8_t>(1U << mapping_.enable);
  const uint8_t high = composePort(value >> 4, rs, false);
  const uint8_t low = composePort(value & 0x0F, rs, false);
  const uint8_t sequence[6] = {
      high, static_cast<uint8_t>(high | enable), high,
      low, static_cast<uint8_t>(low | enable), low};
  return sendExpanderBytes(sequence, sizeof(sequence));
}

bool LcdDisplay::sendCommand(uint8_t command) {
  if (!writeLcdByte(command, false)) return false;
  if (command == 0x01 || command == 0x02) {
    delay(2);
  } else {
    delayMicroseconds(50);
  }
  return true;
}

bool LcdDisplay::begin() {
  ready_ = false;
  for (uint8_t row = 0; row < com8::kLcdRows; ++row) rowCached_[row] = false;
  if (address7Bit_ > 0x7F) return false;

  const uint8_t initialPort = composePort(0, false, false);
  if (!sendExpanderBytes(&initialPort, 1)) return false;
  delay(50);
  if (!writeNibble(0x03, false)) return false;
  delay(5);
  if (!writeNibble(0x03, false)) return false;
  delayMicroseconds(150);
  if (!writeNibble(0x03, false)) return false;
  delayMicroseconds(150);
  if (!writeNibble(0x02, false)) return false;

  // HD44780 em interface de 4 bits; 0x28 tambem atende controladores 20x4.
  if (!sendCommand(0x28) || !sendCommand(0x08) || !sendCommand(0x01) ||
      !sendCommand(0x06) || !sendCommand(0x0C)) {
    return false;
  }
  ready_ = true;
  return true;
}

bool LcdDisplay::setBacklight(bool enabled) {
  backlightEnabled_ = enabled;
  if (!ready_) return false;
  const uint8_t port = composePort(0, false, false);
  return sendExpanderBytes(&port, 1);
}

bool LcdDisplay::ready() const { return ready_; }

bool LcdDisplay::writeLine(uint8_t row, const char *line) {
  static const uint8_t offsets[com8::kLcdRows] PROGMEM = {
      0x00, 0x40, 0x14, 0x54};
  if (row >= com8::kLcdRows || line == nullptr) return false;
  const uint8_t address = static_cast<uint8_t>(
      0x80 | (pgm_read_byte(&offsets[row])));
  if (!sendCommand(address)) return false;

  uint8_t column = 0;
  while (column < com8::kLcdColumns) {
    uint8_t bytes[kCharactersPerTransfer * 6];
    uint8_t used = 0;
    uint8_t chars = 0;
    while (chars < kCharactersPerTransfer &&
           column < com8::kLcdColumns) {
      const uint8_t value = static_cast<uint8_t>(line[column++]);
      const uint8_t high = composePort(value >> 4, true, false);
      const uint8_t low = composePort(value & 0x0F, true, false);
      const uint8_t enable = static_cast<uint8_t>(1U << mapping_.enable);
      bytes[used++] = high;
      bytes[used++] = static_cast<uint8_t>(high | enable);
      bytes[used++] = high;
      bytes[used++] = low;
      bytes[used++] = static_cast<uint8_t>(low | enable);
      bytes[used++] = low;
      ++chars;
    }
    if (!sendExpanderBytes(bytes, used)) return false;
  }
  return true;
}

bool LcdDisplay::render(const menucontroller::MenuController &menu) {
  if (!ready_) return false;
  DisplayFrame frame;
  clearFrame(frame);
  const uint8_t selected = menu.highlightedIndex();

  switch (menu.currentScreen()) {
    case menucontroller::Screen::MainMenu:
      putCenteredNormalized(frame, 0, "MENU PRINCIPAL");
      for (uint8_t option = 0; option < menu.optionCount() && option < 2;
           ++option) {
        char label[24] = {};
        if (menu.getOptionName(option, label, sizeof(label))) {
          frame[option + 1][0] = option == selected ? '>' : ' ';
          putNormalized(frame, option + 1, 2, label, 18);
        }
      }
      break;

    case menucontroller::Screen::ReadMode:
      putText(frame, 0, 0, "APROXIME O CARTAO");
      putText(frame, 3, 0, "VOLTAR: MENU");
      break;

    case menucontroller::Screen::KitSelection:
      for (uint8_t kit = 0; kit < menu.optionCount() && kit < 4; ++kit) {
        char label[kitcatalog::kKitNameCapacity] = {};
        if (menu.getOptionName(kit, label, sizeof(label))) {
          frame[kit][0] = kit == selected ? '>' : ' ';
          putText(frame, kit, 2, label);
        }
      }
      break;

    case menucontroller::Screen::CardSelection:
      return renderWriteOperation(menu, "Selecione");

    case menucontroller::Screen::OperationStatus:
      return renderWriteOperation(menu, "Aproxime");
  }
  return updateFrame(frame);
}
bool LcdDisplay::renderReadOperation(const char *cardName,
                                     const char *code) {
  if (!ready_) return false;
  DisplayFrame frame;
  clearFrame(frame);
  putCenteredNormalized(frame, 0, "Aproxime o cartao");
  putText(frame, 1, 0, "Carta:");
  putNormalized(frame, 1, 7, cardName, 13);
  putText(frame, 2, 0, "Codigo:");
  putNormalized(frame, 2, 8, code, 12);
  putText(frame, 3, 0, "Voltar: MENU");
  return updateFrame(frame);
}

bool LcdDisplay::renderWriteOperation(
    const menucontroller::MenuController &menu, const char *status) {
  if (!ready_) return false;
  DisplayFrame frame;
  clearFrame(frame);

  char kitName[kitcatalog::kKitNameCapacity] = {};
  char cardName[cardcatalog::kNameCapacity] = {};
  char code[cardcatalog::kCodeCapacity] = {};
  uint8_t kitIndex = 0;
  uint8_t cardCount = 0;
  if (!menu.getSelectedKitName(kitName, sizeof(kitName)) ||
      !menu.getSelectedKitIndex(kitIndex) ||
      !kitcatalog::getKitCardCount(kitIndex, cardCount) ||
      !menu.getSelectedCardName(cardName, sizeof(cardName)) ||
      !menu.getSelectedCardCode(code, sizeof(code))) {
    return false;
  }

  putText(frame, 0, 0, "Kit ");
  putNormalized(frame, 0, 4, kitName, 8);
  uint8_t column = 4;
  while (column < 12 && kitName[column - 4] != '\0') ++column;
  if (column < com8::kLcdColumns) frame[0][column++] = ' ';
  const uint8_t position = static_cast<uint8_t>(menu.highlightedIndex() + 1);
  putNumber(frame, 0, column, position);
  column += position >= 10 ? 2 : 1;
  if (column < com8::kLcdColumns) frame[0][column++] = '/';
  putNumber(frame, 0, column, cardCount);

  putText(frame, 1, 0, "Carta:");
  putNormalized(frame, 1, 7, cardName, 13);
  putText(frame, 2, 0, "Codigo:");
  putNormalized(frame, 2, 8, code, 12);
  putText(frame, 3, 0, "Status:");
  putNormalized(frame, 3, 8, status, 12);
  return updateFrame(frame);
}
bool LcdDisplay::renderStatus(const char *line0, const char *line1,
                              const char *line2, const char *line3) {
  if (!ready_) return false;
  DisplayFrame frame;
  clearFrame(frame);
  const char *lines[com8::kLcdRows] = {line0, line1, line2, line3};
  for (uint8_t row = 0; row < com8::kLcdRows; ++row) {
    putNormalized(frame, row, 0, lines[row], com8::kLcdColumns);
  }
  return updateFrame(frame);
}

bool LcdDisplay::updateFrame(
    const char frame[com8::kLcdRows][com8::kLcdColumns + 1]) {
  bool success = true;
  for (uint8_t row = 0; row < com8::kLcdRows; ++row) {
    if (!rowCached_[row] || !sameLine(frame[row], cachedLines_[row])) {
      if (writeLine(row, frame[row])) {
        for (uint8_t column = 0; column <= com8::kLcdColumns; ++column) {
          cachedLines_[row][column] = frame[row][column];
        }
        rowCached_[row] = true;
      } else {
        success = false;
      }
    }
  }
  return success;
}
}  // namespace lcddisplay





