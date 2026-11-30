#pragma once

#include <Arduino.h>
#include "CardCatalog.h"

namespace menucontroller {

enum class Screen : uint8_t {
  MainMenu,
  ReadMode,
  KitSelection,
  CardSelection,
  OperationStatus
};

class MenuController {
 public:
  MenuController();

  void reset();
  Screen currentScreen() const;
  bool isReadMode() const;
  bool isCardOperationScreen() const;
  uint8_t highlightedIndex() const;
  uint8_t optionCount() const;

  bool getOptionName(uint8_t optionIndex, char *destination,
                     size_t destinationSize) const;
  bool getHighlightedOptionName(char *destination,
                                size_t destinationSize) const;

  bool next();
  bool up();
  bool down();
  bool previous();
  bool select();
  bool back();

  bool getSelectedKitIndex(uint8_t &kitIndex) const;
  bool getSelectedKitName(char *destination, size_t destinationSize) const;
  bool getSelectedCardName(char *destination, size_t destinationSize) const;
  bool getSelectedCardCode(char *destination, size_t destinationSize) const;

 private:
  Screen screen_;
  uint8_t mainCursor_;
  uint8_t kitCursor_;
  uint8_t cardCursor_;
  uint8_t selectedKit_;
  uint8_t selectedCardPosition_;
  bool hasSelectedKit_;
  bool hasSelectedCard_;

  bool moveCursor(bool forward);
  bool getSelectedCard(cardcatalog::Card &card) const;
};

}  // namespace menucontroller
