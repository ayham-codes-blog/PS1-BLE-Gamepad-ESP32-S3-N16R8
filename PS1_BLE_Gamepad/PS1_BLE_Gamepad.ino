#include <BleGamepad.h>
#include "esp_ota_ops.h"
#include "esp_partition.h"

// Direct Retro-Go-style PSX/PS2 SPI reader (wired PS1 + 2.4GHz wireless receivers)
const byte PIN_PSX_DAT = 15; // DI (10k pull-up to 3.3V)
const byte PIN_PSX_CMD = 16; // DO
const byte PIN_PSX_ATT = 17; // CS1
const byte PIN_PSX_CLK = 18; // CLK

uint8_t psxData[9];
uint16_t btnCurr = 0;

// Standard PSX button bitmasks
#define PSX_SELECT   (1 << 0)
#define PSX_L3       (1 << 1)
#define PSX_R3       (1 << 2)
#define PSX_START    (1 << 3)
#define PSX_UP       (1 << 4)
#define PSX_RIGHT    (1 << 5)
#define PSX_DOWN     (1 << 6)
#define PSX_LEFT     (1 << 7)
#define PSX_L2       (1 << 8)
#define PSX_R2       (1 << 9)
#define PSX_L1       (1 << 10)
#define PSX_R1       (1 << 11)
#define PSX_TRIANGLE (1 << 12)
#define PSX_CIRCLE   (1 << 13)
#define PSX_CROSS    (1 << 14)
#define PSX_SQUARE   (1 << 15)

BleGamepad bleGamepad("PS1 BLE Controller", "Espressif", 100);

void psxInit() {
  pinMode(PIN_PSX_DAT, INPUT_PULLUP);
  pinMode(PIN_PSX_CMD, OUTPUT);
  pinMode(PIN_PSX_ATT, OUTPUT);
  pinMode(PIN_PSX_CLK, OUTPUT);
  digitalWrite(PIN_PSX_ATT, HIGH);
  digitalWrite(PIN_PSX_CLK, HIGH);
  digitalWrite(PIN_PSX_CMD, HIGH);
}

byte psxTransfer(byte outByte) {
  byte inByte = 0;
  for (int i = 0; i < 8; i++) {
    digitalWrite(PIN_PSX_CMD, (outByte & (1 << i)) ? HIGH : LOW);
    digitalWrite(PIN_PSX_CLK, LOW);
    delayMicroseconds(12);
    if (digitalRead(PIN_PSX_DAT)) inByte |= (1 << i);
    digitalWrite(PIN_PSX_CLK, HIGH);
    delayMicroseconds(12);
  }
  delayMicroseconds(20);
  return inByte;
}

bool psxPoll() {
  digitalWrite(PIN_PSX_ATT, LOW);
  delayMicroseconds(20);
  psxData[0] = psxTransfer(0x01);
  psxData[1] = psxTransfer(0x42);
  psxData[2] = psxTransfer(0x00);
  psxData[3] = psxTransfer(0x00);
  psxData[4] = psxTransfer(0x00);
  if ((psxData[1] & 0xF0) == 0x70) {
    for (int i = 5; i < 9; i++) psxData[i] = psxTransfer(0x00);
  } else {
    psxData[5] = psxData[6] = psxData[7] = psxData[8] = 128;
  }
  digitalWrite(PIN_PSX_ATT, HIGH);

  if (psxData[2] == 0x5A) {
    btnCurr = ~((uint16_t)psxData[3] | ((uint16_t)psxData[4] << 8));
    return true;
  }
  btnCurr = 0;
  return false;
}

bool btnPressed(uint16_t mask) {
  return (btnCurr & mask) != 0;
}

int16_t formatAxis(byte val) {
  int diff = (int)val - 128;
  if (abs(diff) < 12) return 0;
  if (diff < -127) diff = -127;
  if (diff > 127) diff = 127;
  return (int16_t)(diff * 258);
}

void returnToBootMenu() {
  const esp_partition_t* bootMenu = esp_partition_find_first(
      ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, "boot-menu");
  if (bootMenu != NULL) {
    esp_ota_set_boot_partition(bootMenu);
    esp_restart();
  }
}

void setup() {
  psxInit();

  BleGamepadConfiguration config;
  config.setAutoReport(false);
  config.setControllerType(CONTROLLER_TYPE_GAMEPAD);
  config.setAxesMin(-32767);
  config.setAxesMax(32767);
  bleGamepad.begin(&config);
}

void loop() {
  if (!psxPoll()) {
    delay(10);
    return;
  }

  // Hold SELECT + START + L1 + R1 to reboot back into Boot Menu (0x4C0000)
  if (btnPressed(PSX_SELECT) && btnPressed(PSX_START) &&
      btnPressed(PSX_L1) && btnPressed(PSX_R1)) {
    returnToBootMenu();
  }

  if (bleGamepad.isConnected()) {
    btnPressed(PSX_CROSS)    ? bleGamepad.press(BUTTON_1) : bleGamepad.release(BUTTON_1);
    btnPressed(PSX_CIRCLE)   ? bleGamepad.press(BUTTON_2) : bleGamepad.release(BUTTON_2);
    btnPressed(PSX_SQUARE)   ? bleGamepad.press(BUTTON_3) : bleGamepad.release(BUTTON_3);
    btnPressed(PSX_TRIANGLE) ? bleGamepad.press(BUTTON_4) : bleGamepad.release(BUTTON_4);
    btnPressed(PSX_L1)       ? bleGamepad.press(BUTTON_5) : bleGamepad.release(BUTTON_5);
    btnPressed(PSX_R1)       ? bleGamepad.press(BUTTON_6) : bleGamepad.release(BUTTON_6);
    btnPressed(PSX_L2)       ? bleGamepad.press(BUTTON_7) : bleGamepad.release(BUTTON_7);
    btnPressed(PSX_R2)       ? bleGamepad.press(BUTTON_8) : bleGamepad.release(BUTTON_8);
    btnPressed(PSX_SELECT)   ? bleGamepad.press(BUTTON_9) : bleGamepad.release(BUTTON_9);
    btnPressed(PSX_START)    ? bleGamepad.press(BUTTON_10): bleGamepad.release(BUTTON_10);
    btnPressed(PSX_L3)       ? bleGamepad.press(BUTTON_11): bleGamepad.release(BUTTON_11);
    btnPressed(PSX_R3)       ? bleGamepad.press(BUTTON_12): bleGamepad.release(BUTTON_12);

    uint8_t hat = HAT_CENTERED;
    bool up = btnPressed(PSX_UP);
    bool down = btnPressed(PSX_DOWN);
    bool left = btnPressed(PSX_LEFT);
    bool right = btnPressed(PSX_RIGHT);

    if (up && right) hat = HAT_UP_RIGHT;
    else if (up && left) hat = HAT_UP_LEFT;
    else if (down && right) hat = HAT_DOWN_RIGHT;
    else if (down && left) hat = HAT_DOWN_LEFT;
    else if (up) hat = HAT_UP;
    else if (down) hat = HAT_DOWN;
    else if (left) hat = HAT_LEFT;
    else if (right) hat = HAT_RIGHT;
    bleGamepad.setHat1(hat);

    // Analog bytes: Right X=psxData[5], Right Y=psxData[6], Left X=psxData[7], Left Y=psxData[8]
    bleGamepad.setRightThumb(formatAxis(psxData[5]), formatAxis(psxData[6]));
    bleGamepad.setLeftThumb(formatAxis(psxData[7]), formatAxis(psxData[8]));

    bleGamepad.sendReport();
  }
  delay(10);
}
