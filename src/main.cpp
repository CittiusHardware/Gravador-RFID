#include <Arduino.h>
#include <Wire.h>
#include "BoardConfig.h"
#include "Mfrc522Diagnostics.h"
#include "MifareReadOperation.h"
#include "MifareWriteTransaction.h"
#include "RfidStartupGate.h"
#include "MenuController.h"
#include "ButtonController.h"
#include "LcdDisplay.h"

using namespace com8;
using menucontroller::MenuController;
using lcddisplay::LcdDisplay;

namespace {
MenuController g_menu;
buttons::ButtonController g_buttons(kButtonDebounceMs);
Mfrc522Diagnostics g_reader(kRfidChipSelectPin, kHardwareSsPin);
mifareread::Operation g_readOperation = []() {
  mifareread::ReadOnlyIo io = {};
  io.context = &g_reader;
  io.authenticateKeyA = [](void *context, const Mfrc522CardInfo &card,
                           uint8_t block, const uint8_t key[6]) {
    return static_cast<Mfrc522Diagnostics *>(context)->authenticateKeyA(
        card, block, key);
  };
  io.readBlock = [](void *context, uint8_t block, uint8_t *data,
                    uint8_t length) {
    return static_cast<Mfrc522Diagnostics *>(context)->readBlock(
        block, data, length);
  };
  io.haltAndStopCrypto1 = [](void *context) {
    static_cast<Mfrc522Diagnostics *>(context)->haltAndStopCrypto1();
  };
  return mifareread::Operation(io);
}();
mifareread::Result g_readResult = {};
mifarewrite::Transaction g_writeTransaction(g_reader.transactionIo());
LcdDisplay g_lcd(kLcdI2cAddress7Bit, kLcdExpanderMapping);
rfidstartup::Gate g_startupGate;
bool g_displayReady = false;

enum class OperationState : uint8_t {
  Idle,
  WaitingForCard,
  Authenticating,
  Reading,
  WriteReady,
  Writing,
  Verifying,
  Finished
};
OperationState g_operationState = OperationState::Idle;
bool g_readOnlyOperation = false;
Mfrc522CardInfo g_detectedCard = {};
Mfrc522Status g_operationStatus = Mfrc522Status::NotInitialized;
uint32_t g_detectionAttempts = 0;
unsigned long g_nextCardPollAt = 0;
unsigned long g_lastDetectionLogAt = 0;
 unsigned long g_readResultShownAt = 0;
 bool g_wakeHaltedCard = true;

const uint8_t kDefaultKeyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
constexpr uint8_t kBlock4 = 4;
constexpr unsigned long kCardPollIntervalMs = 80;
constexpr unsigned long kDetectionLogIntervalMs = 2000;
 constexpr unsigned long kReadResultMinDisplayMs = 2500;

#if COM8_SERIAL_DIAGNOSTICS
void printHexByte(uint8_t value) {
  if (value < 0x10) Serial.print('0');
  Serial.print(value, HEX);
}

void printByteArray(const uint8_t *data, uint8_t length) {
  for (uint8_t i = 0; i < length; ++i) {
    if (i) Serial.print(' ');
    printHexByte(data[i]);
  }
  Serial.println();
}

void printReaderDiagnostics(const Mfrc522Diagnostic &d) {
  Serial.print(F("MFRC522 VersionReg antes=0x"));
  printHexByte(d.versionBeforeReset);
  Serial.print(F(" depois=0x"));
  printHexByte(d.versionAfterInit);
  Serial.print(F("; SPI="));
  Serial.print(d.spiResponding ? F("responde") : F("sem resposta"));
  Serial.print(F("; CS GPIO="));
  Serial.print(d.chipSelectPin);
  Serial.print(F("; soft reset="));
  Serial.print(d.softResetComplete ? F("OK") : F("falhou"));
  Serial.print(F("; config="));
  Serial.print(d.registerSetupComplete ? F("OK") : F("falhou"));
  Serial.print(F("; TxMode=0x"));
  printHexByte(d.txModeReg);
  Serial.print(F(" RxMode=0x"));
  printHexByte(d.rxModeReg);
  Serial.print(F(" TxControl=0x"));
  printHexByte(d.txControlReg);
  Serial.print(F("; antena="));
  Serial.print(d.antennaEnabled ? F("ON") : F("OFF"));
  Serial.print(F("; inicio="));
  Serial.println(d.initialized ? F("OK") : F("falhou"));
}

void printCardInfo(const Mfrc522CardInfo &card) {
  Serial.print(F("UID="));
  for (uint8_t i = 0; i < card.uidSize; ++i) {
    if (i) Serial.print(' ');
    printHexByte(card.uid[i]);
  }
  Serial.print(F(" SAK=0x"));
  printHexByte(card.sak);
  Serial.print(F(" tipo="));
  Serial.print(mfrc522CardTypeLabel(card.type));
  Serial.print(F(" Classic="));
  Serial.println(card.mifareClassicCompatible ? F("sim") : F("nao"));
}

void printDetection(uint32_t attempt, Mfrc522Status status) {
  const Mfrc522ExchangeDiagnostic d = g_reader.lastExchangeDiagnostic();
  Serial.print(F("Busca #"));
  Serial.print(attempt);
  Serial.print(F(" status="));
  Serial.print(mfrc522StatusLabel(status));
  Serial.print(F(" etapa="));
  switch (d.stage) {
    case Mfrc522ExchangeStage::WakeUp: Serial.print(F("WUPA")); break;
    case Mfrc522ExchangeStage::Select: Serial.print(F("SELECT")); break;
    case Mfrc522ExchangeStage::Other: Serial.print(F("RFID")); break;
    default: Serial.print(F("nenhuma")); break;
  }
  Serial.print(F(" IRQ=0x"));
  printHexByte(d.comIrq);
  Serial.print(F(" ErrorReg=0x"));
  printHexByte(d.error);
  Serial.print(F(" FIFO="));
  Serial.println(d.fifoLevel);
}

void printStage(const __FlashStringHelper *label, Mfrc522Status status) {
  Serial.print(label);
  Serial.print(F(": "));
  Serial.println(mfrc522StatusLabel(status));
}
#endif

void showStatus(const char *line0, const char *line1 = "",
                const char *line2 = "", const char *line3 = "") {
  if (g_displayReady) g_lcd.renderStatus(line0, line1, line2, line3);
}

void showWriteStatus(const char *state) {
  if (g_displayReady) g_lcd.renderWriteOperation(g_menu, state);
}
void finishReadMessage(const char *card, const char *code) {
  g_reader.haltAndStopCrypto1();
  g_operationState = OperationState::Finished;
  if (g_displayReady) g_lcd.renderReadOperation(card, code);
  g_readResultShownAt = millis();
}
void finishOperation(const char *status, const char *detail = "") {
  if (g_readOnlyOperation) {
    finishReadMessage(status, "");
  } else {
    g_reader.haltAndStopCrypto1();
    g_operationState = OperationState::Finished;
    showWriteStatus(status);
  }
#if COM8_SERIAL_DIAGNOSTICS
  Serial.print(F("RFID finalizado: "));
  Serial.println(status);
  if (detail[0] != '\0') Serial.println(detail);
#endif
}
void beginWaitingForCard(bool readOnly, bool wakeHaltedCard = true) {
  g_readOnlyOperation = readOnly;
  g_wakeHaltedCard = wakeHaltedCard;
  g_detectedCard = {};
  g_operationStatus = Mfrc522Status::NotInitialized;
  g_detectionAttempts = 0;
  g_lastDetectionLogAt = millis();
  g_nextCardPollAt = millis();
  g_operationState = OperationState::WaitingForCard;
  if (readOnly) {
    g_readResult = {};
    if (g_displayReady) g_lcd.renderReadOperation("", "");
  } else {
    g_writeTransaction.reset();
    showWriteStatus("Aproxime");
  }
#if COM8_SERIAL_DIAGNOSTICS
  Serial.println(readOnly
      ? F("Estado LER: aguardando cartao, sem timeout de interface e sem escrita.")
      : F("Estado GRAVAR: aguardando cartao; ENTER na carta autorizou uma gravação."));
#endif
}
void beginWriteOperation() {
  if (!g_reader.isInitialized()) {
    g_readOnlyOperation = false;
    g_operationState = OperationState::Finished;
    showWriteStatus("FALHA NO RFID");
    return;
  }
  beginWaitingForCard(false);
}

void beginReadOperation() {
  if (!g_reader.isInitialized()) {
    g_readOnlyOperation = true;
    g_operationState = OperationState::Finished;
    showStatus("FALHA NO RFID", "Leitor indisponivel", "ENTER: TENTAR", "VOLTAR: MENU");
    return;
  }
  beginWaitingForCard(true);
}

void cancelOperation() {
  if (g_readOnlyOperation) {
    g_readOperation.cancel();
  } else {
    g_writeTransaction.cancelBeforeWrite();
  }
  g_reader.haltAndStopCrypto1();
  g_operationState = OperationState::Idle;
  g_readOnlyOperation = false;
  if (g_menu.back() && g_displayReady) g_lcd.render(g_menu);
#if COM8_SERIAL_DIAGNOSTICS
  Serial.println(F("Operacao cancelada antes do comando de escrita."));
#endif
}

void showReadResult() {
  const char *name = g_readResult.knownCode
      ? g_readResult.card.name
      : "Desconhecida";
  const char *code = g_readResult.hasFormattedCode
      ? g_readResult.code
      : "N/D";
  finishReadMessage(name, code);
#if COM8_SERIAL_DIAGNOSTICS
  if (g_readResult.knownCode) {
    Serial.print(F("Carta: "));
    Serial.print(g_readResult.card.name);
    Serial.print(F(" codigo="));
    Serial.println(g_readResult.code);
  } else if (g_readResult.hasFormattedCode) {
    Serial.print(F("Codigo *XXX* sem correspondencia: "));
    Serial.println(g_readResult.code);
  } else {
    Serial.println(F("Bytes 11-15 sem formato *XXX*; leitura valida."));
  }
#endif
}
void printWritePayload(const char *code) {
#if COM8_SERIAL_DIAGNOSTICS
  Serial.print(F("Bloco 4 original: "));
  printByteArray(g_writeTransaction.originalData(), 16);
  Serial.print(F("Payload: "));
  printByteArray(g_writeTransaction.payload(), 16);
  Serial.print(F("Bytes 0-10 preservados; codigo *"));
  Serial.print(code);
  Serial.println(F("*; preservacao e adaptacao provisoria."));
#else
  (void)code;
#endif
}

void processOperation(const buttons::ButtonEvents &events) {
  const bool writeInProgress = g_operationState == OperationState::Writing ||
                               g_operationState == OperationState::Verifying;
  if (events.back && g_operationState != OperationState::Finished &&
      !writeInProgress) {
    cancelOperation();
    return;
  }
  if (events.back && g_operationState == OperationState::Finished) {
    g_operationState = OperationState::Idle;
    g_readOnlyOperation = false;
    if (g_menu.back() && g_displayReady) g_lcd.render(g_menu);
    return;
  }
  if (g_operationState == OperationState::Finished) {
    if (g_readOnlyOperation &&
        millis() - g_readResultShownAt >= kReadResultMinDisplayMs) {
      beginWaitingForCard(true, false);
    }
    return;
  }

  const unsigned long now = millis();
  switch (g_operationState) {
    case OperationState::WaitingForCard:
      if (static_cast<long>(now - g_nextCardPollAt) < 0) return;
      g_nextCardPollAt = now + kCardPollIntervalMs;
      ++g_detectionAttempts;
      g_operationStatus = g_reader.detectCard(g_detectedCard,
          !g_readOnlyOperation || g_wakeHaltedCard);
      if (g_operationStatus == Mfrc522Status::NoCard) {
#if COM8_SERIAL_DIAGNOSTICS
        if (now - g_lastDetectionLogAt >= kDetectionLogIntervalMs) {
          printDetection(g_detectionAttempts, g_operationStatus);
          g_lastDetectionLogAt = now;
        }
#endif
        return;
      }
      if (g_operationStatus != Mfrc522Status::Ok) {
#if COM8_SERIAL_DIAGNOSTICS
        printDetection(g_detectionAttempts, g_operationStatus);
#endif
        finishOperation("Falha detect",
                        "Consulte a Serial");
        return;
      }
#if COM8_SERIAL_DIAGNOSTICS
      Serial.print(F("Cartao detectado na busca #"));
      Serial.println(g_detectionAttempts);
      printCardInfo(g_detectedCard);
#endif
      if (!g_detectedCard.mifareClassicCompatible) {
        finishOperation("Incompativel", "Requer MIFARE Classic");
        return;
      }
      g_operationState = OperationState::Authenticating;
      if (g_readOnlyOperation) {
        if (g_displayReady) g_lcd.renderReadOperation("Detectado", "");
      } else {
        showWriteStatus("Detectado");
      }
      return;

    case OperationState::Authenticating:
      if (g_readOnlyOperation) {
#if COM8_SERIAL_DIAGNOSTICS
        Serial.println(F("LER: autenticando Key A no bloco 4."));
#endif
        if (g_displayReady) g_lcd.renderReadOperation("Autenticando...", "");
        g_operationStatus = g_readOperation.authenticate(
            g_detectedCard, kDefaultKeyA, g_readResult);
        if (g_operationStatus == Mfrc522Status::Ok) {
          g_operationState = OperationState::Reading;
          if (g_displayReady) g_lcd.renderReadOperation("Lendo bloco 4...", "");
        } else {
          finishOperation("Falha auth",
                          "Consulte a Serial");
        }
      } else {
        g_operationStatus = g_writeTransaction.authenticate(
            g_detectedCard, kDefaultKeyA);
        if (g_operationStatus == Mfrc522Status::Ok) {
          g_operationState = OperationState::Reading;
          showWriteStatus("Lendo bloco");
        } else {
          finishOperation("Falha auth",
                          "Consulte a Serial");
        }
      }
#if COM8_SERIAL_DIAGNOSTICS
      printStage(F("Autenticacao Key A / bloco 4"), g_operationStatus);
#endif
      return;

    case OperationState::Reading:
      if (g_readOnlyOperation) {
        g_operationStatus = g_readOperation.readBlock4(g_readResult);
#if COM8_SERIAL_DIAGNOSTICS
        printStage(F("Leitura MIFARE bloco 4"), g_readResult.readStatus);
        if (g_operationStatus == Mfrc522Status::Ok) {
          Serial.print(F("Bloco 4, 16 bytes: "));
          printByteArray(g_readResult.block4, sizeof(g_readResult.block4));
        }
#endif
        if (g_operationStatus == Mfrc522Status::Ok) {
          showReadResult();
        } else {
          finishOperation("Erro leitura",
                          "Consulte a Serial");
        }
        return;
      } else {
        char code[cardcatalog::kCodeCapacity] = {};
        if (!g_menu.getSelectedCardCode(code, sizeof(code))) {
          finishOperation("Erro codigo", "Nenhuma escrita iniciada");
          return;
        }
        g_operationStatus = g_writeTransaction.readCurrentAndBuild(code);
#if COM8_SERIAL_DIAGNOSTICS
        printStage(F("Leitura inicial do bloco 4"),
                   g_writeTransaction.initialReadStatus());
#endif
        if (g_operationStatus != Mfrc522Status::Ok) {
          finishOperation("Erro leitura",
                          "Consulte a Serial");
          return;
        }
        printWritePayload(code);
        g_operationState = OperationState::WriteReady;
        showWriteStatus("Gravando");
        return;
      }

    case OperationState::WriteReady:
      // Selecionar a carta já autorizou esta única gravação. Um VOLTAR que
      // chega antes deste ponto ainda cancela a transação sem escrever.
      g_operationState = OperationState::Writing;
      g_operationStatus = g_writeTransaction.writeOnce();
#if COM8_SERIAL_DIAGNOSTICS
      printStage(F("MIFARE_Write / ACK"), g_operationStatus);
#endif
      if (g_operationStatus != Mfrc522Status::Ok) {
        finishOperation("Falha grav.",
                        "Consulte a Serial");
        return;
      }
      g_operationState = OperationState::Verifying;
      showWriteStatus("Verificando");
      return;

    case OperationState::Verifying:
      g_operationStatus = g_writeTransaction.verify();
#if COM8_SERIAL_DIAGNOSTICS
      printStage(F("Verificacao pos-gravacao"), g_operationStatus);
      if (g_operationStatus == Mfrc522Status::Ok) {
        Serial.print(F("Bloco 4 verificado: "));
        printByteArray(g_writeTransaction.verifiedData(), 16);
      }
#endif
      if (g_operationStatus == Mfrc522Status::Ok) {
        finishOperation("Gravado", "16 bytes verificados");
      } else {
        finishOperation("Falha grav.", "Verificacao divergente");
      }
      return;

    case OperationState::Idle:
    case OperationState::Finished:
    default:
      return;
  }
}

void printInitialDiagnostics(const Mfrc522Diagnostic &d) {
#if COM8_SERIAL_DIAGNOSTICS
  Serial.println(F("Gravador RFID - v1.2"));
  Serial.print(F("Serial baud="));
  Serial.println(COM8_SERIAL_BAUD);
  Serial.print(F("CPU clock="));
  Serial.print(F_CPU / 1000000UL);
  Serial.println(F(" MHz"));
  Serial.println(F("RST sem GPIO; NRSTPD deve permanecer HIGH no hardware."));
  Serial.print(F("CS RFID GPIO "));
  Serial.println(kRfidChipSelectPin);
  printReaderDiagnostics(d);
#else
  (void)d;
#endif
}

const char *readerFailureText(const Mfrc522Diagnostic &d) {
  if (!d.spiResponding && !d.registerSetupComplete) return "SPI/REGISTROS";
  if (!d.softResetComplete) return "RESET";
  if (!d.registerSetupComplete) return "CONFIG REG";
  if (!d.antennaEnabled) return "ANTENA";
  return "ERRO RFID";
}

void initializeReader() {
  g_reader.begin();
  const Mfrc522Diagnostic d = g_reader.diagnoseAndInitialize();
  printInitialDiagnostics(d);
  if (d.initialized) {
    showStatus("RFID OK", "CS: GPIO 42", "Leitor respondendo", "Abrindo menu...");
    g_startupGate.initializationResult(true, millis());
  } else {
    showStatus("FALHA NO RFID", readerFailureText(d), "ENTER=TENTAR NOVO");
    g_startupGate.initializationResult(false, millis());
  }
}
}  // namespace

void setup() {
#if COM8_SERIAL_DIAGNOSTICS
  Serial.begin(COM8_SERIAL_BAUD);
#endif
  g_menu.reset();
  g_buttons.begin();
  Wire.begin();
  Wire.setClock(kTwiClockHz);
  g_displayReady = g_lcd.begin();
  initializeReader();
}

void loop() {
  const buttons::ButtonEvents events = g_buttons.poll();
  if (g_startupGate.state() == rfidstartup::State::RetryRequired) {
    if (g_startupGate.retryRequested(events.enter)) initializeReader();
    return;
  }
  if (g_startupGate.state() == rfidstartup::State::ReadyMessage) {
    if (!g_startupGate.update(millis())) return;
    if (g_displayReady) g_lcd.render(g_menu);
    return;
  }
  if (!g_startupGate.operationsEnabled()) return;

  if (g_operationState != OperationState::Idle) {
    processOperation(events);
    return;
  }

  bool changed = false;
  if (events.up && g_menu.up()) changed = true;
  if (events.down && g_menu.down()) changed = true;
  if (events.enter && g_menu.select()) changed = true;
  if (events.back && g_menu.back()) changed = true;
  if (!changed) return;

  if (events.enter && g_menu.isReadMode()) {
    beginReadOperation();
  } else if (events.enter && g_menu.isCardOperationScreen()) {
    beginWriteOperation();
  } else if (g_displayReady) {
    g_lcd.render(g_menu);
  }
}






