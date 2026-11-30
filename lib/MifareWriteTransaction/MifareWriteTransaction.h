#pragma once

#include <Arduino.h>
#include "Mfrc522Diagnostics.h"

namespace mifarewrite {

enum class Phase : uint8_t {
  Idle,
  Authenticated,
  ReadyToWrite,
  ReadyToVerify,
  Completed,
  Cancelled,
  Failed
};

class Transaction {
 public:
  explicit Transaction(const com8::MifareClassicIo &io);

  bool reset();
  com8::Mfrc522Status authenticate(const com8::Mfrc522CardInfo &card,
                                   const uint8_t keyA[6]);
  com8::Mfrc522Status readCurrentAndBuild(const char code[4]);
  // Convenience wrapper that runs authentication and initial read in order.
  bool cancelBeforeWrite();
  com8::Mfrc522Status writeOnce();
  com8::Mfrc522Status verify();

  Phase phase() const;
  com8::Mfrc522Status status() const;
  com8::Mfrc522Status authenticationStatus() const;
  com8::Mfrc522Status initialReadStatus() const;
  bool writeAttempted() const;
  const uint8_t *originalData() const;
  const uint8_t *payload() const;
  const uint8_t *verifiedData() const;

 private:
  com8::MifareClassicIo io_;
  Phase phase_;
  com8::Mfrc522Status status_;
  com8::Mfrc522Status authenticationStatus_;
  com8::Mfrc522Status initialReadStatus_;
  bool writeAttempted_;
  uint8_t original_[16];
  uint8_t payload_[16];
  uint8_t verified_[16];

  void fail(com8::Mfrc522Status status);
};

}  // namespace mifarewrite





