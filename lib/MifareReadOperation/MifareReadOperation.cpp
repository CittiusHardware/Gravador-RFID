#include "MifareReadOperation.h"

namespace mifareread {
namespace {
constexpr uint8_t kBlock4 = 4;
constexpr uint8_t kBlock4Length = 16;
constexpr uint8_t kCodeOffset = 11;
constexpr uint8_t kCodeLength = 5;
}

Operation::Operation(const ReadOnlyIo &io)
    : io_(io), selectedCard_{}, authenticated_(false) {}

com8::Mfrc522Status Operation::authenticate(
    const com8::Mfrc522CardInfo &selectedCard, const uint8_t keyA[6],
    Result &result) {
  result = {};
  result.status = com8::Mfrc522Status::CommunicationError;
  result.authenticationStatus = com8::Mfrc522Status::Pending;
  result.readStatus = com8::Mfrc522Status::Pending;
  selectedCard_ = selectedCard;
  authenticated_ = false;
  if (!selectedCard.mifareClassicCompatible || selectedCard.uidSize < 4 ||
      keyA == nullptr || io_.authenticateKeyA == nullptr ||
      io_.readBlock == nullptr) {
    result.status = com8::Mfrc522Status::UnsupportedCard;
    return result.status;
  }
  result.authenticationStatus = io_.authenticateKeyA(
      io_.context, selectedCard_, kBlock4, keyA);
  result.status = result.authenticationStatus;
  authenticated_ = result.status == com8::Mfrc522Status::Ok;
  if (!authenticated_ && io_.haltAndStopCrypto1 != nullptr)
    io_.haltAndStopCrypto1(io_.context);
  return result.status;
}

com8::Mfrc522Status Operation::readBlock4(Result &result) {
  if (!authenticated_) {
    result.status = com8::Mfrc522Status::AuthenticationFailed;
    return result.status;
  }
  result.readStatus = io_.readBlock(io_.context, kBlock4,
      result.block4, kBlock4Length);
  authenticated_ = false;
  if (io_.haltAndStopCrypto1 != nullptr)
    io_.haltAndStopCrypto1(io_.context);
  if (result.readStatus != com8::Mfrc522Status::Ok) {
    result.status = result.readStatus;
    return result.status;
  }
  result.hasFormattedCode = cardcatalog::parseRfidText(
      &result.block4[kCodeOffset], kCodeLength, result.code);
  if (result.hasFormattedCode) {
    result.knownCode = cardcatalog::findCardByCode(
        result.code, result.catalogIndex, result.card);
  }
  // A readable block is successful even when bytes 11-15 are unknown.
  result.status = com8::Mfrc522Status::Ok;
  return result.status;
}

void Operation::cancel() {
  if (authenticated_ && io_.haltAndStopCrypto1 != nullptr)
    io_.haltAndStopCrypto1(io_.context);
  authenticated_ = false;
}

}  // namespace mifareread


