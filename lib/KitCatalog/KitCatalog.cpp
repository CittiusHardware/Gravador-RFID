#include "KitCatalog.h"

#include <avr/pgmspace.h>

namespace kitcatalog {
namespace {

const char kKitNames[kKitCount][kKitNameCapacity] PROGMEM = {
    "VERMELHO", "VERDE", "AZUL", "LARANJA"};

const uint8_t kKitCardCounts[kKitCount] PROGMEM = {
    cardcatalog::kCardCount, cardcatalog::kCardCount,
    cardcatalog::kCardCount, cardcatalog::kCardCount};

// Cada linha é independente e contém índices do CardCatalog. No catálogo
// inicial todos apontam, em ordem, para as mesmas 25 cartas.
const uint8_t kKitCardIndices[kKitCount][kMaximumCardsPerKit] PROGMEM = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24},
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24},
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24},
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24},
};

void clearKitName(char *destination, size_t destinationSize) {
  if (destination != nullptr && destinationSize > 0) {
    destination[0] = '\0';
  }
}

}  // namespace

uint8_t getKitCount() { return kKitCount; }

bool getKitName(uint8_t kitIndex, char *destination, size_t destinationSize) {
  if (kitIndex >= kKitCount || destination == nullptr ||
      destinationSize == 0) {
    clearKitName(destination, destinationSize);
    return false;
  }

  size_t i = 0;
  for (; i < destinationSize && i < kKitNameCapacity; ++i) {
    const char value = static_cast<char>(pgm_read_byte(&kKitNames[kitIndex][i]));
    destination[i] = value;
    if (value == '\0') {
      return true;
    }
  }

  clearKitName(destination, destinationSize);
  return false;
}

bool getKitCardCount(uint8_t kitIndex, uint8_t &count) {
  if (kitIndex >= kKitCount) {
    count = 0;
    return false;
  }

  count = pgm_read_byte(&kKitCardCounts[kitIndex]);
  return count <= kMaximumCardsPerKit;
}

bool getCardCatalogIndex(uint8_t kitIndex, uint8_t cardPosition,
                         uint8_t &catalogIndex) {
  uint8_t count = 0;
  if (!getKitCardCount(kitIndex, count) || cardPosition >= count) {
    catalogIndex = 0;
    return false;
  }

  catalogIndex = pgm_read_byte(&kKitCardIndices[kitIndex][cardPosition]);
  if (catalogIndex >= cardcatalog::kCardCount) {
    catalogIndex = 0;
    return false;
  }
  return true;
}

bool getCard(uint8_t kitIndex, uint8_t cardPosition,
             cardcatalog::Card &card) {
  uint8_t catalogIndex = 0;
  if (!getCardCatalogIndex(kitIndex, cardPosition, catalogIndex)) {
    card.id = 0;
    card.name[0] = '\0';
    card.code[0] = '\0';
    return false;
  }
  return cardcatalog::getCardByIndex(catalogIndex, card);
}

}  // namespace kitcatalog

