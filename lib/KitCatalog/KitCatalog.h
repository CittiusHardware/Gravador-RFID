#pragma once

#include <Arduino.h>
#include "CardCatalog.h"

namespace kitcatalog {

constexpr uint8_t kKitCount = 4;
constexpr uint8_t kMaximumCardsPerKit = cardcatalog::kCardCount;
constexpr size_t kKitNameCapacity = 9;

enum class KitIndex : uint8_t {
  Red = 0,
  Green = 1,
  Blue = 2,
  Orange = 3
};

uint8_t getKitCount();
bool getKitName(uint8_t kitIndex, char *destination, size_t destinationSize);
bool getKitCardCount(uint8_t kitIndex, uint8_t &count);

// Retorna um índice 0..24 do CardCatalog, não o ID da carta (1..25).
bool getCardCatalogIndex(uint8_t kitIndex, uint8_t cardPosition,
                         uint8_t &catalogIndex);
bool getCard(uint8_t kitIndex, uint8_t cardPosition,
             cardcatalog::Card &card);

}  // namespace kitcatalog
