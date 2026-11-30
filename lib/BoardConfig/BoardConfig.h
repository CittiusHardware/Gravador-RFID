#pragma once

#include <Arduino.h>

// Configuracoes reversiveis. Hipoteses de hardware estao marcadas abaixo.
#ifndef COM8_RFID_CS_PIN
#define COM8_RFID_CS_PIN 42  // Confirmado pelo usuario; pode ser sobrescrito na configuracao.
#endif
#ifndef COM8_HARDWARE_SS_PIN
#define COM8_HARDWARE_SS_PIN 53
#endif
#ifndef COM8_SERIAL_DIAGNOSTICS
#define COM8_SERIAL_DIAGNOSTICS 1
#endif
#ifndef COM8_SERIAL_BAUD
#define COM8_SERIAL_BAUD 9600UL
#endif

// Botoes confirmados pelo usuario. A polaridade e o modo eletrico continuam
// configuraveis porque a ligacao eletrica ainda nao foi medida.
#ifndef COM8_BUTTON_UP_PIN
#define COM8_BUTTON_UP_PIN 47
#endif
#ifndef COM8_BUTTON_DOWN_PIN
#define COM8_BUTTON_DOWN_PIN 38
#endif
#ifndef COM8_BUTTON_ENTER_PIN
#define COM8_BUTTON_ENTER_PIN 49
#endif
#ifndef COM8_BUTTON_BACK_PIN
#define COM8_BUTTON_BACK_PIN 48
#endif
#ifndef COM8_BUTTON_INPUT_MODE
#define COM8_BUTTON_INPUT_MODE INPUT_PULLUP
#endif
#ifndef COM8_BUTTON_ACTIVE_LEVEL
#define COM8_BUTTON_ACTIVE_LEVEL LOW
#endif
#ifndef COM8_BUTTON_DEBOUNCE_MS
#define COM8_BUTTON_DEBOUNCE_MS 30UL
#endif

// Display confirmado: LCD 20x4 I2C no endereco de 7 bits 0x27.
#ifndef COM8_LCD_ADDRESS_7BIT
#define COM8_LCD_ADDRESS_7BIT 0x27
#endif
#ifndef COM8_LCD_COLUMNS
#define COM8_LCD_COLUMNS 20
#endif
#ifndef COM8_LCD_ROWS
#define COM8_LCD_ROWS 4
#endif
#ifndef COM8_LCD_SDA_PIN
#define COM8_LCD_SDA_PIN 20
#endif
#ifndef COM8_LCD_SCL_PIN
#define COM8_LCD_SCL_PIN 21
#endif

// HIPOTESE CONFIGURAVEL: mapa PCF8574 comum. Confirmar no backpack antes
// de concluir que sinais RS/RW/EN/backlight e D4-D7 estao nesses bits.
#ifndef COM8_LCD_P0_RS
#define COM8_LCD_P0_RS 0
#endif
#ifndef COM8_LCD_P1_RW
#define COM8_LCD_P1_RW 1
#endif
#ifndef COM8_LCD_P2_EN
#define COM8_LCD_P2_EN 2
#endif
#ifndef COM8_LCD_P3_BACKLIGHT
#define COM8_LCD_P3_BACKLIGHT 3
#endif
#ifndef COM8_LCD_P4_D4
#define COM8_LCD_P4_D4 4
#endif
#ifndef COM8_LCD_P5_D5
#define COM8_LCD_P5_D5 5
#endif
#ifndef COM8_LCD_P6_D6
#define COM8_LCD_P6_D6 6
#endif
#ifndef COM8_LCD_P7_D7
#define COM8_LCD_P7_D7 7
#endif
#ifndef COM8_LCD_BACKLIGHT_ACTIVE_LEVEL
#define COM8_LCD_BACKLIGHT_ACTIVE_LEVEL HIGH
#endif

namespace com8 {

constexpr uint8_t kRfidChipSelectPin = COM8_RFID_CS_PIN;
constexpr uint8_t kHardwareSsPin = COM8_HARDWARE_SS_PIN;
constexpr uint32_t kTwiClockHz = 100000UL;

constexpr uint8_t kButtonUpPin = COM8_BUTTON_UP_PIN;
constexpr uint8_t kButtonDownPin = COM8_BUTTON_DOWN_PIN;
constexpr uint8_t kButtonEnterPin = COM8_BUTTON_ENTER_PIN;
constexpr uint8_t kButtonBackPin = COM8_BUTTON_BACK_PIN;
constexpr uint8_t kButtonInputMode = COM8_BUTTON_INPUT_MODE;
constexpr uint8_t kButtonActiveLevel = COM8_BUTTON_ACTIVE_LEVEL;
constexpr unsigned long kButtonDebounceMs = COM8_BUTTON_DEBOUNCE_MS;

constexpr uint8_t kLcdI2cAddress7Bit = COM8_LCD_ADDRESS_7BIT;
constexpr uint8_t kLcdColumns = COM8_LCD_COLUMNS;
constexpr uint8_t kLcdRows = COM8_LCD_ROWS;
constexpr uint8_t kLcdSdaPin = COM8_LCD_SDA_PIN;
constexpr uint8_t kLcdSclPin = COM8_LCD_SCL_PIN;

struct LcdExpanderMapping {
  uint8_t rs;
  uint8_t rw;
  uint8_t enable;
  uint8_t backlight;
  uint8_t data4;
  uint8_t data5;
  uint8_t data6;
  uint8_t data7;
  bool backlightActiveHigh;
};

constexpr LcdExpanderMapping kLcdExpanderMapping = {
    COM8_LCD_P0_RS, COM8_LCD_P1_RW, COM8_LCD_P2_EN,
    COM8_LCD_P3_BACKLIGHT, COM8_LCD_P4_D4, COM8_LCD_P5_D5,
    COM8_LCD_P6_D6, COM8_LCD_P7_D7,
    COM8_LCD_BACKLIGHT_ACTIVE_LEVEL == HIGH};

static_assert(kLcdI2cAddress7Bit <= 0x7F,
              "O endereco I2C do LCD deve ter 7 bits");
static_assert(kLcdColumns == 20 && kLcdRows == 4,
              "Este renderer foi configurado para LCD 20x4");
static_assert(COM8_LCD_P0_RS < 8 && COM8_LCD_P1_RW < 8 && COM8_LCD_P2_EN < 8 &&
                  COM8_LCD_P3_BACKLIGHT < 8 && COM8_LCD_P4_D4 < 8 &&
                  COM8_LCD_P5_D5 < 8 && COM8_LCD_P6_D6 < 8 &&
                  COM8_LCD_P7_D7 < 8,
              "Cada sinal do expansor deve estar entre P0 e P7");

}  // namespace com8




