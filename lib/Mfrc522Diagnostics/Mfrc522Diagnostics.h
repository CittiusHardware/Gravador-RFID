#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

namespace com8 {

enum class Mfrc522Status : uint8_t {
  Ok,
  NotInitialized,
  NoCard,
  Timeout,
  Collision,
  CrcError,
  CommunicationError,
  BufferOverflow,
  UnsupportedCard,
  AuthenticationFailed,
  ReadFailed,
  AckInvalid,
  WriteFailed,
  VerificationFailed,
  Pending,
  OperationCancelled,
  InvalidBlock
};

enum class Mfrc522CardType : uint8_t {
  Unknown,
  MifareClassicMini,
  MifareClassic1K,
  MifareClassic4K,
  Other
};

struct Mfrc522CardInfo {
  uint8_t uid[10];
  uint8_t uidSize;
  uint8_t sak;
  Mfrc522CardType type;
  bool mifareClassicCompatible;
};

enum class Mfrc522ExchangeStage : uint8_t {
  None,
  WakeUp,
  Select,
  Other
};

struct Mfrc522ExchangeDiagnostic {
  Mfrc522ExchangeStage stage;
  Mfrc522Status status;
  uint8_t comIrq;
  uint8_t error;
  uint8_t fifoLevel;
};

struct Mfrc522Diagnostic {
  uint8_t chipSelectPin;
  uint8_t versionBeforeReset;
  uint8_t versionAfterInit;
  bool spiResponding;
  bool softResetComplete;
  bool registerSetupComplete;
  bool antennaEnabled;
  uint8_t txModeReg;
  uint8_t rxModeReg;
  uint8_t modWidthReg;
  uint8_t txControlReg;
  bool initialized;
};

struct MifareClassicIo {
  void *context;
  Mfrc522Status (*authenticateKeyA)(void *context,
                                    const Mfrc522CardInfo &card,
                                    uint8_t block, const uint8_t keyA[6]);
  Mfrc522Status (*readBlock)(void *context, uint8_t block,
                             uint8_t *data, uint8_t length);
  Mfrc522Status (*writeBlock)(void *context, uint8_t block,
                              const uint8_t *data, uint8_t length);
  void (*haltAndStopCrypto1)(void *context);
};

class Mfrc522Diagnostics {
 public:
  Mfrc522Diagnostics(uint8_t chipSelectPin, uint8_t hardwareSsPin);

  void begin();
  Mfrc522Diagnostic diagnoseAndInitialize();
  uint8_t readVersionRegister();
  uint8_t chipSelectPin() const;
  bool isInitialized() const;
  Mfrc522ExchangeDiagnostic lastExchangeDiagnostic() const;
  MifareClassicIo transactionIo();

  Mfrc522Status detectCard(Mfrc522CardInfo &card,
                           bool wakeHaltedCard = true);
  Mfrc522Status authenticateKeyA(const Mfrc522CardInfo &card, uint8_t block,
                                 const uint8_t keyA[6]);
  Mfrc522Status readBlock(uint8_t block, uint8_t *data, uint8_t length);
  Mfrc522Status writeBlock(uint8_t block, const uint8_t *data,
                           uint8_t length);
  void haltAndStopCrypto1();

 private:
  static Mfrc522Status ioAuthenticate(void *context,
                                      const Mfrc522CardInfo &card,
                                      uint8_t block, const uint8_t keyA[6]);
  static Mfrc522Status ioRead(void *context, uint8_t block,
                              uint8_t *data, uint8_t length);
  static Mfrc522Status ioWrite(void *context, uint8_t block,
                               const uint8_t *data, uint8_t length);
  static void ioHalt(void *context);

  static Mfrc522Status mapLibraryStatus(MFRC522::StatusCode status);
  void captureExchange(Mfrc522ExchangeStage stage, Mfrc522Status status);

  uint8_t chipSelectPin_;
  uint8_t hardwareSsPin_;
  bool begun_;
  bool initialized_;
  bool cardSelected_;
  bool crypto1On_;
  MFRC522 reader_;
  Mfrc522ExchangeDiagnostic lastExchange_;
};

const __FlashStringHelper *mfrc522StatusLabel(Mfrc522Status status);
const __FlashStringHelper *mfrc522CardTypeLabel(Mfrc522CardType type);

}  // namespace com8
