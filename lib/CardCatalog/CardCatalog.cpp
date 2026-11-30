#include "CardCatalog.h"

#include <avr/pgmspace.h>

namespace cardcatalog {
namespace {

const Card kCards[kCardCount] PROGMEM = {
    {1, "ON", "1ON"},
    {2, "OFF", "1OF"},
    {3, "AGUARDE", "2AG"},
    {4, "TEMPO 1 SEGUNDO", "2T1"},
    {5, "TEMPO 3 SEGUNDOS", "2T3"},
    {6, "TEMPO 5 SEGUNDOS", "2T5"},
    {7, "BUZZER", "3BZ"},
    {8, "LED", "3LD"},
    {9, "MAIOR QUE", "4MA"},
    {10, "MENOR QUE", "4ME"},
    {11, "IGUAL", "4IG"},
    {12, "SENSOR DE FORÇA", "5SF"},
    {13, "SENSOR BÚSSOLA", "5BU"},
    {14, "TEMPERATURA E UMIDADE", "5TH"},
    {15, "SENSOR DE TEMPERATURA", "5TM"},
    {16, "SENSOR DE CORRENTE", "5CE"},
    {17, "SENSOR DE PH", "5PH"},
    {18, "SENSOR ULTRASSÔNICO", "5SU"},
    {19, "FREQUÊNCIA CARDÍACA", "5FC"},
    {20, "PRESSÃO DIFERENCIAL", "5PD"},
    {21, "EFEITO HALL", "5EH"},
    {22, "SOM", "5DS"},
    {23, "UMIDADE DO SOLO", "5US"},
    {24, "PROGRAMÁVEL 1", "6P1"},
    {25, "PROGRAMÁVEL 2", "6P2"},
};

void clearOutput(char *destination, size_t destinationSize) {
  if (destination != nullptr && destinationSize > 0) {
    destination[0] = '\0';
  }
}

bool copyRamText(const char *source, char *destination,
                 size_t destinationSize) {
  if (source == nullptr || destination == nullptr || destinationSize == 0) {
    clearOutput(destination, destinationSize);
    return false;
  }

  size_t length = 0;
  while (source[length] != '\0') {
    ++length;
  }
  if (length + 1 > destinationSize) {
    clearOutput(destination, destinationSize);
    return false;
  }

  for (size_t i = 0; i <= length; ++i) {
    destination[i] = source[i];
  }
  return true;
}

}  // namespace

bool getCardByIndex(uint8_t index, Card &card) {
  if (index >= kCardCount) {
    card.id = 0;
    card.name[0] = '\0';
    card.code[0] = '\0';
    return false;
  }

  memcpy_P(&card, &kCards[index], sizeof(Card));
  return true;
}

bool getCardName(uint8_t index, char *destination, size_t destinationSize) {
  Card card;
  if (!getCardByIndex(index, card)) {
    clearOutput(destination, destinationSize);
    return false;
  }
  return copyRamText(card.name, destination, destinationSize);
}

bool getCardCode(uint8_t index, char *destination, size_t destinationSize) {
  Card card;
  if (!getCardByIndex(index, card)) {
    clearOutput(destination, destinationSize);
    return false;
  }
  return copyRamText(card.code, destination, destinationSize);
}

bool formatRfidText(const char *threeCharacterCode, char *destination,
                    size_t destinationSize) {
  if (destination == nullptr || destinationSize < kRfidTextCapacity ||
      threeCharacterCode == nullptr || threeCharacterCode[0] == '\0' ||
      threeCharacterCode[1] == '\0' || threeCharacterCode[2] == '\0' ||
      threeCharacterCode[3] != '\0') {
    clearOutput(destination, destinationSize);
    return false;
  }

  destination[0] = '*';
  destination[1] = threeCharacterCode[0];
  destination[2] = threeCharacterCode[1];
  destination[3] = threeCharacterCode[2];
  destination[4] = '*';
  destination[5] = '\0';
  return true;
}

bool parseRfidText(const uint8_t *data, size_t length, char code[4]) {
  if (code == nullptr) return false;
  code[0] = code[1] = code[2] = code[3] = '\0';
  if (data == nullptr || length != 5 || data[0] != '*' || data[4] != '*')
    return false;
  for (uint8_t i = 1; i <= 3; ++i) {
    if (data[i] < 0x21 || data[i] > 0x7E || data[i] == '*') return false;
    code[i - 1] = static_cast<char>(data[i]);
  }
  return true;
}

bool findCardByCode(const char code[4], uint8_t &index, Card &card) {
  index = 0;
  if (code == nullptr || code[0] == '\0' || code[1] == '\0' ||
      code[2] == '\0' || code[3] != '\0') {
    card.id = 0; card.name[0] = '\0'; card.code[0] = '\0';
    return false;
  }
  for (uint8_t i = 0; i < kCardCount; ++i) {
    Card candidate;
    if (!getCardByIndex(i, candidate)) continue;
    if (candidate.code[0] == code[0] && candidate.code[1] == code[1] &&
        candidate.code[2] == code[2] && candidate.code[3] == '\0') {
      index = i;
      card = candidate;
      return true;
    }
  }
  card.id = 0; card.name[0] = '\0'; card.code[0] = '\0';
  return false;
}

bool getRfidText(uint8_t index, char *destination, size_t destinationSize) {
  Card card;
  if (!getCardByIndex(index, card)) {
    clearOutput(destination, destinationSize);
    return false;
  }
  return formatRfidText(card.code, destination, destinationSize);
}

}  // namespace cardcatalog
