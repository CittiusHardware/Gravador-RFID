#include "MifareWriteTransaction.h"

namespace mifarewrite {
namespace {
constexpr uint8_t kBlock4 = 4;
constexpr uint8_t kBlockBytes = 16;
constexpr uint8_t kPreservedBytes = 11;
constexpr com8::Mfrc522Status kPending = com8::Mfrc522Status::Pending;
}

Transaction::Transaction(const com8::MifareClassicIo &io)
    : io_(io), phase_(Phase::Idle), status_(kPending),
      authenticationStatus_(kPending), initialReadStatus_(kPending),
      writeAttempted_(false) {}

bool Transaction::reset() {
  if (phase_ == Phase::Authenticated ||
      phase_ == Phase::ReadyToWrite ||
      phase_ == Phase::ReadyToVerify) {
    return false;
  }
  phase_ = Phase::Idle;
  status_ = authenticationStatus_ = initialReadStatus_ = kPending;
  writeAttempted_ = false;
  for (uint8_t i = 0; i < kBlockBytes; ++i) {
    original_[i] = payload_[i] = verified_[i] = 0;
  }
  return true;
}

void Transaction::fail(com8::Mfrc522Status status) {
  status_ = status;
  phase_ = Phase::Failed;
  if (io_.haltAndStopCrypto1 != nullptr) io_.haltAndStopCrypto1(io_.context);
}

com8::Mfrc522Status Transaction::authenticate(
    const com8::Mfrc522CardInfo &card, const uint8_t keyA[6]) {
  if (phase_ != Phase::Idle || writeAttempted_) return kPending;
  if (!card.mifareClassicCompatible || card.uidSize < 4 || keyA == nullptr) {
    authenticationStatus_ = com8::Mfrc522Status::UnsupportedCard;
    fail(authenticationStatus_);
    return status_;
  }

  authenticationStatus_ = io_.authenticateKeyA == nullptr
      ? com8::Mfrc522Status::CommunicationError
      : io_.authenticateKeyA(io_.context, card, kBlock4, keyA);
  status_ = authenticationStatus_;
  if (status_ != com8::Mfrc522Status::Ok) {
    fail(status_);
    return status_;
  }
  phase_ = Phase::Authenticated;
  return status_;
}

com8::Mfrc522Status Transaction::readCurrentAndBuild(const char code[4]) {
  if (phase_ != Phase::Authenticated || code == nullptr ||
      code[0] == '\0' || code[1] == '\0' || code[2] == '\0') {
    return kPending;
  }
  initialReadStatus_ = io_.readBlock == nullptr
      ? com8::Mfrc522Status::CommunicationError
      : io_.readBlock(io_.context, kBlock4, original_, sizeof(original_));
  status_ = initialReadStatus_;
  if (status_ != com8::Mfrc522Status::Ok) {
    fail(status_);
    return status_;
  }

  for (uint8_t i = 0; i < kPreservedBytes; ++i) payload_[i] = original_[i];
  payload_[11] = '*';
  payload_[12] = static_cast<uint8_t>(code[0]);
  payload_[13] = static_cast<uint8_t>(code[1]);
  payload_[14] = static_cast<uint8_t>(code[2]);
  payload_[15] = '*';
  phase_ = Phase::ReadyToWrite;
  status_ = com8::Mfrc522Status::Ok;
  return status_;
}

bool Transaction::cancelBeforeWrite() {
  if ((phase_ != Phase::Authenticated &&
       phase_ != Phase::ReadyToWrite) || writeAttempted_) {
    return false;
  }
  phase_ = Phase::Cancelled;
  status_ = com8::Mfrc522Status::OperationCancelled;
  if (io_.haltAndStopCrypto1 != nullptr) io_.haltAndStopCrypto1(io_.context);
  return true;
}

com8::Mfrc522Status Transaction::writeOnce() {
  if (phase_ != Phase::ReadyToWrite || writeAttempted_) {
    return com8::Mfrc522Status::Pending;
  }
  // Latch before touching the RF interface: an error can leave card state uncertain.
  writeAttempted_ = true;
  status_ = io_.writeBlock == nullptr
      ? com8::Mfrc522Status::CommunicationError
      : io_.writeBlock(io_.context, kBlock4, payload_, sizeof(payload_));
  if (status_ != com8::Mfrc522Status::Ok) {
    phase_ = Phase::Failed;
    if (io_.haltAndStopCrypto1 != nullptr) io_.haltAndStopCrypto1(io_.context);
    return status_;
  }
  phase_ = Phase::ReadyToVerify;
  return status_;
}

com8::Mfrc522Status Transaction::verify() {
  if (phase_ != Phase::ReadyToVerify || !writeAttempted_) {
    return com8::Mfrc522Status::Pending;
  }
  status_ = io_.readBlock == nullptr
      ? com8::Mfrc522Status::CommunicationError
      : io_.readBlock(io_.context, kBlock4, verified_, sizeof(verified_));
  if (status_ != com8::Mfrc522Status::Ok) {
    status_ = com8::Mfrc522Status::VerificationFailed;
    phase_ = Phase::Failed;
    if (io_.haltAndStopCrypto1 != nullptr) io_.haltAndStopCrypto1(io_.context);
    return status_;
  }

  for (uint8_t i = 0; i < kBlockBytes; ++i) {
    if (verified_[i] != payload_[i]) {
      status_ = com8::Mfrc522Status::VerificationFailed;
      phase_ = Phase::Failed;
      if (io_.haltAndStopCrypto1 != nullptr) io_.haltAndStopCrypto1(io_.context);
      return status_;
    }
  }

  phase_ = Phase::Completed;
  status_ = com8::Mfrc522Status::Ok;
  if (io_.haltAndStopCrypto1 != nullptr) io_.haltAndStopCrypto1(io_.context);
  return status_;
}

Phase Transaction::phase() const { return phase_; }
com8::Mfrc522Status Transaction::status() const { return status_; }
com8::Mfrc522Status Transaction::authenticationStatus() const {
  return authenticationStatus_;
}
com8::Mfrc522Status Transaction::initialReadStatus() const {
  return initialReadStatus_;
}
bool Transaction::writeAttempted() const { return writeAttempted_; }
const uint8_t *Transaction::originalData() const { return original_; }
const uint8_t *Transaction::payload() const { return payload_; }
const uint8_t *Transaction::verifiedData() const { return verified_; }

}  // namespace mifarewrite







