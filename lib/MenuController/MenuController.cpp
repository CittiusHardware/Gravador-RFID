#include "MenuController.h"

#include <avr/pgmspace.h>

#include "KitCatalog.h"

namespace menucontroller {
namespace {

constexpr uint8_t kMainMenuOptionCount = 2;
const char kMainMenuOptions[kMainMenuOptionCount][8] PROGMEM = {
    "GRAVAR", "LER"};
const char kReadPrompt[] PROGMEM = "APROXIME O CARTAO";

void clearText(char *out, size_t size) {
  if (out != nullptr && size > 0) out[0] = '\0';
}

bool copyRamText(const char *source, char *out, size_t size) {
  if (source == nullptr || out == nullptr || size == 0) {
    clearText(out, size);
    return false;
  }

  size_t i = 0;
  for (; i < size && source[i] != '\0'; ++i) out[i] = source[i];
  if (i == size) {
    clearText(out, size);
    return false;
  }
  out[i] = '\0';
  return true;
}

bool copyFlashText(const char *source, char *out, size_t size) {
  if (source == nullptr || out == nullptr || size == 0) {
    clearText(out, size);
    return false;
  }

  for (size_t i = 0; i < size; ++i) {
    const char value = static_cast<char>(pgm_read_byte(source + i));
    out[i] = value;
    if (value == '\0') return true;
  }
  clearText(out, size);
  return false;
}

}  // namespace

MenuController::MenuController() { reset(); }

void MenuController::reset() {
  screen_ = Screen::MainMenu;
  mainCursor_ = kitCursor_ = cardCursor_ = selectedKit_ =
      selectedCardPosition_ = 0;
  hasSelectedKit_ = hasSelectedCard_ = false;
}

Screen MenuController::currentScreen() const { return screen_; }

bool MenuController::isReadMode() const { return screen_ == Screen::ReadMode; }

bool MenuController::isCardOperationScreen() const {
  return screen_ == Screen::OperationStatus && hasSelectedCard_;
}

uint8_t MenuController::highlightedIndex() const {
  switch (screen_) {
    case Screen::MainMenu:
      return mainCursor_;
    case Screen::KitSelection:
      return kitCursor_;
    case Screen::CardSelection:
    case Screen::OperationStatus:
      return cardCursor_;
    default:
      return 0;
  }
}

uint8_t MenuController::optionCount() const {
  switch (screen_) {
    case Screen::MainMenu:
      return kMainMenuOptionCount;
    case Screen::KitSelection:
      return kitcatalog::getKitCount();
    case Screen::CardSelection: {
      uint8_t count = 0;
      return hasSelectedKit_ &&
                     kitcatalog::getKitCardCount(selectedKit_, count)
                 ? count
                 : 0;
    }
    default:
      return 0;
  }
}

bool MenuController::getOptionName(uint8_t option, char *out,
                                   size_t size) const {
  switch (screen_) {
    case Screen::MainMenu:
      if (option < kMainMenuOptionCount)
        return copyFlashText(kMainMenuOptions[option], out, size);
      break;
    case Screen::KitSelection:
      if (option < kitcatalog::getKitCount())
        return kitcatalog::getKitName(option, out, size);
      break;
    case Screen::CardSelection: {
      uint8_t count = 0;
      cardcatalog::Card card;
      if (hasSelectedKit_ &&
          kitcatalog::getKitCardCount(selectedKit_, count) && option < count &&
          kitcatalog::getCard(selectedKit_, option, card)) {
        return copyRamText(card.name, out, size);
      }
      break;
    }
    default:
      break;
  }

  clearText(out, size);
  return false;
}

bool MenuController::getHighlightedOptionName(char *out, size_t size) const {
  if (screen_ == Screen::ReadMode)
    return copyFlashText(kReadPrompt, out, size);
  if (screen_ == Screen::OperationStatus)
    return getSelectedCardName(out, size);
  return getOptionName(highlightedIndex(), out, size);
}

bool MenuController::moveCursor(bool forward) {
  const uint8_t count = optionCount();
  if (count == 0) return false;

  uint8_t *cursor = nullptr;
  if (screen_ == Screen::MainMenu)
    cursor = &mainCursor_;
  else if (screen_ == Screen::KitSelection)
    cursor = &kitCursor_;
  else if (screen_ == Screen::CardSelection)
    cursor = &cardCursor_;
  else
    return false;

  *cursor = forward
                ? static_cast<uint8_t>((*cursor + 1) % count)
                : (*cursor == 0 ? static_cast<uint8_t>(count - 1)
                                : static_cast<uint8_t>(*cursor - 1));
  if (screen_ == Screen::CardSelection) hasSelectedCard_ = false;
  return true;
}

bool MenuController::next() { return moveCursor(true); }
bool MenuController::previous() { return moveCursor(false); }
bool MenuController::up() {
  return screen_ == Screen::CardSelection ? next() : previous();
}

bool MenuController::down() {
  return screen_ == Screen::CardSelection ? previous() : next();
}

bool MenuController::select() {
  switch (screen_) {
    case Screen::MainMenu:
      if (mainCursor_ >= kMainMenuOptionCount) return false;
      if (mainCursor_ == 0) {
        screen_ = Screen::KitSelection;
        kitCursor_ = cardCursor_ = 0;
        hasSelectedKit_ = hasSelectedCard_ = false;
      } else {
        screen_ = Screen::ReadMode;
        hasSelectedKit_ = hasSelectedCard_ = false;
      }
      return true;

    case Screen::KitSelection:
      if (kitCursor_ >= kitcatalog::getKitCount()) return false;
      selectedKit_ = kitCursor_;
      hasSelectedKit_ = true;
      hasSelectedCard_ = false;
      cardCursor_ = 0;
      screen_ = Screen::CardSelection;
      return true;

    case Screen::CardSelection: {
      uint8_t catalogIndex = 0;
      if (!hasSelectedKit_ ||
          !kitcatalog::getCardCatalogIndex(selectedKit_, cardCursor_,
                                           catalogIndex)) {
        return false;
      }
      selectedCardPosition_ = cardCursor_;
      hasSelectedCard_ = true;
      screen_ = Screen::OperationStatus;
      return true;
    }

    default:
      return false;
  }
}

bool MenuController::back() {
  switch (screen_) {
    case Screen::KitSelection:
      screen_ = Screen::MainMenu;
      hasSelectedKit_ = hasSelectedCard_ = false;
      return true;
    case Screen::CardSelection:
      screen_ = Screen::KitSelection;
      kitCursor_ = selectedKit_;
      cardCursor_ = 0;
      hasSelectedCard_ = false;
      return true;
    case Screen::OperationStatus:
      screen_ = Screen::CardSelection;
      cardCursor_ = selectedCardPosition_;
      hasSelectedCard_ = false;
      return true;
    case Screen::ReadMode:
      screen_ = Screen::MainMenu;
      return true;
    case Screen::MainMenu:
    default:
      return false;
  }
}

bool MenuController::getSelectedKitIndex(uint8_t &index) const {
  if (!hasSelectedKit_) {
    index = 0;
    return false;
  }
  index = selectedKit_;
  return true;
}

bool MenuController::getSelectedKitName(char *out, size_t size) const {
  if (!hasSelectedKit_) {
    clearText(out, size);
    return false;
  }
  return kitcatalog::getKitName(selectedKit_, out, size);
}

bool MenuController::getSelectedCard(cardcatalog::Card &card) const {
  if (screen_ == Screen::CardSelection && hasSelectedKit_) {
    return kitcatalog::getCard(selectedKit_, cardCursor_, card);
  }
  if (screen_ == Screen::OperationStatus && hasSelectedCard_) {
    return kitcatalog::getCard(selectedKit_, selectedCardPosition_, card);
  }
  card.id = 0;
  card.name[0] = '\0';
  card.code[0] = '\0';
  return false;
}
bool MenuController::getSelectedCardName(char *out, size_t size) const {
  cardcatalog::Card card;
  if (!getSelectedCard(card)) {
    clearText(out, size);
    return false;
  }
  return copyRamText(card.name, out, size);
}

bool MenuController::getSelectedCardCode(char *out, size_t size) const {
  cardcatalog::Card card;
  if (!getSelectedCard(card)) {
    clearText(out, size);
    return false;
  }
  return copyRamText(card.code, out, size);
}

}  // namespace menucontroller