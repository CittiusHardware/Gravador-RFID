#include "Mfrc522Diagnostics.h"

#include <string.h>

namespace com8 {
namespace {

constexpr uint8_t kBlock4 = 4;
constexpr uint8_t kBlockDataSize = 16;
constexpr uint8_t kMifareReadBufferSize = 18;
constexpr uint8_t kAntennaMask = 0x03;
constexpr uint8_t kPowerDownBit = 0x10;

bool isMifareClassic(MFRC522::PICC_Type type) {
  return type == MFRC522::PICC_TYPE_MIFARE_MINI ||
         type == MFRC522::PICC_TYPE_MIFARE_1K ||
         type == MFRC522::PICC_TYPE_MIFARE_4K;
}

Mfrc522CardType convertCardType(MFRC522::PICC_Type type) {
  switch (type) {
    case MFRC522::PICC_TYPE_MIFARE_MINI:
      return Mfrc522CardType::MifareClassicMini;
    case MFRC522::PICC_TYPE_MIFARE_1K:
      return Mfrc522CardType::MifareClassic1K;
    case MFRC522::PICC_TYPE_MIFARE_4K:
      return Mfrc522CardType::MifareClassic4K;
    case MFRC522::PICC_TYPE_UNKNOWN:
    case MFRC522::PICC_TYPE_NOT_COMPLETE:
      return Mfrc522CardType::Unknown;
    default:
      return Mfrc522CardType::Other;
  }
}

}  // namespace

Mfrc522Diagnostics::Mfrc522Diagnostics(uint8_t chipSelectPin,
                                       uint8_t hardwareSsPin)
    : chipSelectPin_(chipSelectPin),
      hardwareSsPin_(hardwareSsPin),
      begun_(false),
      initialized_(false),
      cardSelected_(false),
      crypto1On_(false),
      reader_(chipSelectPin, MFRC522::UNUSED_PIN),
      lastExchange_{} {
  lastExchange_.stage = Mfrc522ExchangeStage::None;
  lastExchange_.status = Mfrc522Status::NotInitialized;
}

void Mfrc522Diagnostics::begin() {
  // Keep the ATmega2560 in SPI master mode; GPIO 53 is not the reader CS.
  pinMode(hardwareSsPin_, OUTPUT);
  digitalWrite(hardwareSsPin_, HIGH);
  pinMode(chipSelectPin_, OUTPUT);
  digitalWrite(chipSelectPin_, HIGH);

  if (!begun_) {
    SPI.begin();
    begun_ = true;
  }

  initialized_ = false;
  cardSelected_ = false;
  crypto1On_ = false;
  lastExchange_.stage = Mfrc522ExchangeStage::None;
  lastExchange_.status = Mfrc522Status::NotInitialized;
}

uint8_t Mfrc522Diagnostics::readVersionRegister() {
  return begun_ ? reader_.PCD_ReadRegister(MFRC522::VersionReg) : 0xFF;
}

uint8_t Mfrc522Diagnostics::chipSelectPin() const {
  return chipSelectPin_;
}

bool Mfrc522Diagnostics::isInitialized() const {
  return initialized_;
}

Mfrc522ExchangeDiagnostic Mfrc522Diagnostics::lastExchangeDiagnostic() const {
  return lastExchange_;
}

Mfrc522Diagnostic Mfrc522Diagnostics::diagnoseAndInitialize() {
  Mfrc522Diagnostic result = {};
  result.chipSelectPin = chipSelectPin_;
  initialized_ = false;
  cardSelected_ = false;
  crypto1On_ = false;
  if (!begun_) return result;

  result.versionBeforeReset = readVersionRegister();
  result.spiResponding = result.versionBeforeReset != 0x00 &&
                         result.versionBeforeReset != 0xFF;

  // The library performs soft reset, standard register setup and antenna-on.
  reader_.PCD_Init();
  result.softResetComplete =
      (reader_.PCD_ReadRegister(MFRC522::CommandReg) & kPowerDownBit) == 0;

  result.txModeReg = reader_.PCD_ReadRegister(MFRC522::TxModeReg);
  result.rxModeReg = reader_.PCD_ReadRegister(MFRC522::RxModeReg);
  result.modWidthReg = reader_.PCD_ReadRegister(MFRC522::ModWidthReg);
  result.txControlReg = reader_.PCD_ReadRegister(MFRC522::TxControlReg);
  result.antennaEnabled =
      (result.txControlReg & kAntennaMask) == kAntennaMask;

  const bool standardConfiguration =
      result.txModeReg == 0x00 &&
      result.rxModeReg == 0x00 &&
      result.modWidthReg == 0x26 &&
      reader_.PCD_ReadRegister(MFRC522::TModeReg) == 0x80 &&
      reader_.PCD_ReadRegister(MFRC522::TPrescalerReg) == 0xA9 &&
      reader_.PCD_ReadRegister(MFRC522::TReloadRegH) == 0x03 &&
      reader_.PCD_ReadRegister(MFRC522::TReloadRegL) == 0xE8 &&
      reader_.PCD_ReadRegister(MFRC522::TxASKReg) == 0x40 &&
      reader_.PCD_ReadRegister(MFRC522::ModeReg) == 0x3D;
  result.registerSetupComplete =
      standardConfiguration && result.antennaEnabled;
  result.versionAfterInit = readVersionRegister();

  // A nonstandard VersionReg value alone does not fail a valid register probe.
  if (result.registerSetupComplete) result.spiResponding = true;

  initialized_ = result.softResetComplete &&
                 result.registerSetupComplete &&
                 result.antennaEnabled;
  result.initialized = initialized_;
  return result;
}

MifareClassicIo Mfrc522Diagnostics::transactionIo() {
  MifareClassicIo io = {};
  io.context = this;
  io.authenticateKeyA = &Mfrc522Diagnostics::ioAuthenticate;
  io.readBlock = &Mfrc522Diagnostics::ioRead;
  io.writeBlock = &Mfrc522Diagnostics::ioWrite;
  io.haltAndStopCrypto1 = &Mfrc522Diagnostics::ioHalt;
  return io;
}

Mfrc522Status Mfrc522Diagnostics::ioAuthenticate(
    void *context, const Mfrc522CardInfo &card, uint8_t block,
    const uint8_t keyA[6]) {
  return static_cast<Mfrc522Diagnostics *>(context)->authenticateKeyA(
      card, block, keyA);
}

Mfrc522Status Mfrc522Diagnostics::ioRead(void *context, uint8_t block,
                                         uint8_t *data, uint8_t length) {
  return static_cast<Mfrc522Diagnostics *>(context)->readBlock(
      block, data, length);
}

Mfrc522Status Mfrc522Diagnostics::ioWrite(void *context, uint8_t block,
                                          const uint8_t *data,
                                          uint8_t length) {
  return static_cast<Mfrc522Diagnostics *>(context)->writeBlock(
      block, data, length);
}

void Mfrc522Diagnostics::ioHalt(void *context) {
  static_cast<Mfrc522Diagnostics *>(context)->haltAndStopCrypto1();
}

Mfrc522Status Mfrc522Diagnostics::mapLibraryStatus(
    MFRC522::StatusCode status) {
  switch (status) {
    case MFRC522::STATUS_OK:
      return Mfrc522Status::Ok;
    case MFRC522::STATUS_TIMEOUT:
      return Mfrc522Status::Timeout;
    case MFRC522::STATUS_COLLISION:
      return Mfrc522Status::Collision;
    case MFRC522::STATUS_CRC_WRONG:
      return Mfrc522Status::CrcError;
    case MFRC522::STATUS_NO_ROOM:
      return Mfrc522Status::BufferOverflow;
    case MFRC522::STATUS_MIFARE_NACK:
      return Mfrc522Status::AckInvalid;
    case MFRC522::STATUS_ERROR:
    case MFRC522::STATUS_INTERNAL_ERROR:
    case MFRC522::STATUS_INVALID:
    default:
      return Mfrc522Status::CommunicationError;
  }
}

void Mfrc522Diagnostics::captureExchange(Mfrc522ExchangeStage stage,
                                         Mfrc522Status status) {
  lastExchange_.stage = stage;
  lastExchange_.status = status;
  if (!begun_) return;

  lastExchange_.comIrq = reader_.PCD_ReadRegister(MFRC522::ComIrqReg);
  lastExchange_.error = reader_.PCD_ReadRegister(MFRC522::ErrorReg);
  lastExchange_.fifoLevel =
      reader_.PCD_ReadRegister(MFRC522::FIFOLevelReg) & 0x7F;
}

Mfrc522Status Mfrc522Diagnostics::detectCard(Mfrc522CardInfo &card,
                                               bool wakeHaltedCard) {
  memset(&card, 0, sizeof(card));
  cardSelected_ = false;
  crypto1On_ = false;
  if (!initialized_) return Mfrc522Status::NotInitialized;

  bool present = reader_.PICC_IsNewCardPresent();
  if (!present && !wakeHaltedCard) {
    captureExchange(Mfrc522ExchangeStage::WakeUp, Mfrc522Status::NoCard);
    return Mfrc522Status::NoCard;
  }
  if (!present) {
    // REQA does not wake a card left in HALT; WUPA allows another poll.
    uint8_t atqa[2] = {};
    uint8_t atqaSize = sizeof(atqa);
    const MFRC522::StatusCode wakeStatus =
        reader_.PICC_WakeupA(atqa, &atqaSize);
    if (wakeStatus == MFRC522::STATUS_TIMEOUT) {
      const bool controllerResponding =
          reader_.PCD_ReadRegister(MFRC522::ModWidthReg) == 0x26 &&
          (reader_.PCD_ReadRegister(MFRC522::TxControlReg) &
           kAntennaMask) == kAntennaMask;
      const Mfrc522Status status = controllerResponding
          ? Mfrc522Status::NoCard
          : Mfrc522Status::CommunicationError;
      captureExchange(Mfrc522ExchangeStage::WakeUp, status);
      return status;
    }
    if (wakeStatus != MFRC522::STATUS_OK) {
      const Mfrc522Status status = mapLibraryStatus(wakeStatus);
      captureExchange(Mfrc522ExchangeStage::WakeUp, status);
      return status;
    }
    present = true;
  }

  if (!present || !reader_.PICC_ReadCardSerial()) {
    captureExchange(Mfrc522ExchangeStage::Select,
                    Mfrc522Status::CommunicationError);
    return Mfrc522Status::CommunicationError;
  }

  const MFRC522::Uid &uid = reader_.uid;
  if (uid.size == 0 || uid.size > sizeof(card.uid)) {
    captureExchange(Mfrc522ExchangeStage::Select,
                    Mfrc522Status::CommunicationError);
    return Mfrc522Status::CommunicationError;
  }

  card.uidSize = uid.size;
  memcpy(card.uid, uid.uidByte, uid.size);
  card.sak = uid.sak;

  const MFRC522::PICC_Type type = MFRC522::PICC_GetType(uid.sak);
  card.type = convertCardType(type);
  card.mifareClassicCompatible = isMifareClassic(type);

  cardSelected_ = true;
  captureExchange(Mfrc522ExchangeStage::Select, Mfrc522Status::Ok);
  return Mfrc522Status::Ok;
}

Mfrc522Status Mfrc522Diagnostics::authenticateKeyA(
    const Mfrc522CardInfo &card, uint8_t block, const uint8_t keyA[6]) {
  if (!initialized_) return Mfrc522Status::NotInitialized;
  if (block != kBlock4) return Mfrc522Status::InvalidBlock;
  if (!cardSelected_ || !card.mifareClassicCompatible ||
      card.uidSize < 4 || keyA == nullptr) {
    return Mfrc522Status::UnsupportedCard;
  }
  if (reader_.uid.size != card.uidSize ||
      memcmp(reader_.uid.uidByte, card.uid, card.uidSize) != 0) {
    return Mfrc522Status::UnsupportedCard;
  }

  MFRC522::MIFARE_Key key = {};
  memcpy(key.keyByte, keyA, sizeof(key.keyByte));
  const MFRC522::StatusCode libraryStatus = reader_.PCD_Authenticate(
      MFRC522::PICC_CMD_MF_AUTH_KEY_A, block, &key, &reader_.uid);

  Mfrc522Status status = Mfrc522Status::AuthenticationFailed;
  if (libraryStatus == MFRC522::STATUS_OK) {
    status = Mfrc522Status::Ok;
  } else if (libraryStatus == MFRC522::STATUS_TIMEOUT) {
    status = Mfrc522Status::Timeout;
  }
  crypto1On_ = status == Mfrc522Status::Ok;
  captureExchange(Mfrc522ExchangeStage::Other, status);
  return status;
}

Mfrc522Status Mfrc522Diagnostics::readBlock(uint8_t block, uint8_t *data,
                                            uint8_t length) {
  if (!initialized_) return Mfrc522Status::NotInitialized;
  if (block != kBlock4) return Mfrc522Status::InvalidBlock;
  if (!crypto1On_) return Mfrc522Status::AuthenticationFailed;
  if (data == nullptr || length < kBlockDataSize) {
    return Mfrc522Status::ReadFailed;
  }

  uint8_t buffer[kMifareReadBufferSize] = {};
  uint8_t bufferSize = sizeof(buffer);
  const MFRC522::StatusCode libraryStatus =
      reader_.MIFARE_Read(block, buffer, &bufferSize);
  Mfrc522Status status = mapLibraryStatus(libraryStatus);

  if (status == Mfrc522Status::Ok && bufferSize < kBlockDataSize) {
    status = Mfrc522Status::ReadFailed;
  }
  if (status == Mfrc522Status::Ok) {
    memcpy(data, buffer, kBlockDataSize);
  } else if (status == Mfrc522Status::AckInvalid) {
    status = Mfrc522Status::ReadFailed;
  }

  captureExchange(Mfrc522ExchangeStage::Other, status);
  return status;
}

Mfrc522Status Mfrc522Diagnostics::writeBlock(uint8_t block,
                                             const uint8_t *data,
                                             uint8_t length) {
  if (!initialized_) return Mfrc522Status::NotInitialized;
  if (block != kBlock4) return Mfrc522Status::InvalidBlock;
  if (!crypto1On_) return Mfrc522Status::AuthenticationFailed;
  if (data == nullptr || length != kBlockDataSize) {
    return Mfrc522Status::WriteFailed;
  }

  uint8_t buffer[kBlockDataSize];
  memcpy(buffer, data, sizeof(buffer));
  const MFRC522::StatusCode libraryStatus =
      reader_.MIFARE_Write(block, buffer, sizeof(buffer));
  const Mfrc522Status status = mapLibraryStatus(libraryStatus);

  captureExchange(Mfrc522ExchangeStage::Other, status);
  return status;
}

void Mfrc522Diagnostics::haltAndStopCrypto1() {
  if (begun_ && initialized_) {
    if (cardSelected_) reader_.PICC_HaltA();
    if (crypto1On_) reader_.PCD_StopCrypto1();
  }
  crypto1On_ = false;
  cardSelected_ = false;
}

const __FlashStringHelper *mfrc522StatusLabel(Mfrc522Status status) {
  switch (status) {
    case Mfrc522Status::Ok: return F("OK");
    case Mfrc522Status::NotInitialized: return F("LEITOR NAO INICIALIZADO");
    case Mfrc522Status::NoCard: return F("SEM CARTAO");
    case Mfrc522Status::Timeout: return F("TIMEOUT");
    case Mfrc522Status::Collision: return F("COLISAO DE CARTOES");
    case Mfrc522Status::CrcError: return F("ERRO CRC");
    case Mfrc522Status::CommunicationError: return F("ERRO COMUNICACAO");
    case Mfrc522Status::BufferOverflow: return F("BUFFER INSUFICIENTE");
    case Mfrc522Status::UnsupportedCard: return F("CARTAO NAO MIFARE CLASSIC");
    case Mfrc522Status::AuthenticationFailed: return F("FALHA AUTH KEY A");
    case Mfrc522Status::ReadFailed: return F("FALHA LEITURA BLOCO");
    case Mfrc522Status::AckInvalid: return F("ACK MIFARE INVALIDO");
    case Mfrc522Status::WriteFailed: return F("FALHA COMANDO ESCRITA");
    case Mfrc522Status::VerificationFailed: return F("VERIFICACAO DIVERGENTE");
    case Mfrc522Status::Pending: return F("PENDENTE");
    case Mfrc522Status::OperationCancelled: return F("OPERACAO CANCELADA");
    case Mfrc522Status::InvalidBlock: return F("BLOCO NAO PERMITIDO");
    default: return F("ERRO RFID DESCONHECIDO");
  }
}

const __FlashStringHelper *mfrc522CardTypeLabel(Mfrc522CardType type) {
  switch (type) {
    case Mfrc522CardType::MifareClassicMini:
      return F("MIFARE CLASSIC MINI");
    case Mfrc522CardType::MifareClassic1K:
      return F("MIFARE CLASSIC 1K");
    case Mfrc522CardType::MifareClassic4K:
      return F("MIFARE CLASSIC 4K");
    case Mfrc522CardType::Other:
      return F("OUTRO TIPO ISO14443-A");
    case Mfrc522CardType::Unknown:
    default:
      return F("TIPO DESCONHECIDO");
  }
}

}  // namespace com8
