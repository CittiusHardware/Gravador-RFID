#pragma once

#include <Arduino.h>

namespace cardcatalog {

// Os índices 0..24 seguem a ordem oficial do catálogo. Kits futuros podem
// compartilhar este catálogo por listas de índices sem duplicar os registros.
constexpr uint8_t kCardCount = 25;
constexpr size_t kNameCapacity = 32;
constexpr size_t kCodeCapacity = 4;
constexpr size_t kRfidTextCapacity = 6;

struct Card {
  uint8_t id;
  char name[kNameCapacity];
  char code[kCodeCapacity];
};

// Copia um registro da Flash para a estrutura fornecida pelo chamador.
bool getCardByIndex(uint8_t index, Card &card);

// As funções de texto terminam a saída com NUL quando o buffer tem tamanho
// suficiente. Em caso de erro, deixam uma string vazia quando possível.
bool getCardName(uint8_t index, char *destination, size_t destinationSize);
bool getCardCode(uint8_t index, char *destination, size_t destinationSize);

// Interpreta somente o envelope de cinco bytes *XXX*; o codigo pode ainda
// nao existir no catalogo. Saida: tres caracteres e terminador NUL.
bool parseRfidText(const uint8_t *data, size_t length, char code[4]);
bool findCardByCode(const char code[4], uint8_t &index, Card &card);

// Formato textual de cinco caracteres "*XXX*" mais terminador NUL.
bool formatRfidText(const char *threeCharacterCode, char *destination,
                    size_t destinationSize);
bool getRfidText(uint8_t index, char *destination, size_t destinationSize);

}  // namespace cardcatalog
