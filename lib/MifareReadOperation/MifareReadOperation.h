#pragma once

#include <Arduino.h>
#include "Mfrc522Diagnostics.h"
#include "CardCatalog.h"

namespace mifareread {

struct ReadOnlyIo {
  void *context;
  com8::Mfrc522Status (*authenticateKeyA)(void *context,
      const com8::Mfrc522CardInfo &card, uint8_t block, const uint8_t keyA[6]);
  com8::Mfrc522Status (*readBlock)(void *context, uint8_t block,
      uint8_t *data, uint8_t length);
  void (*haltAndStopCrypto1)(void *context);
};

struct Result {
  com8::Mfrc522Status status;
  com8::Mfrc522Status authenticationStatus;
  com8::Mfrc522Status readStatus;
  uint8_t block4[16];
  bool hasFormattedCode;
  bool knownCode;
  char code[4];
  uint8_t catalogIndex;
  cardcatalog::Card card;
};

class Operation {
 public:
  explicit Operation(const ReadOnlyIo &io);
  // Operações separadas para que Serial/LCD indiquem cada etapa.
  com8::Mfrc522Status authenticate(const com8::Mfrc522CardInfo &selectedCard,
      const uint8_t keyA[6], Result &result);
  com8::Mfrc522Status readBlock4(Result &result);
  void cancel();
 private:
  ReadOnlyIo io_;
  com8::Mfrc522CardInfo selectedCard_;
  bool authenticated_;
};

}  // namespace mifareread
