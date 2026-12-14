#include <PsxControllerBitBang.h>
#include <BleGamepad.h>
#include "esp_ota_ops.h"
#include "esp_partition.h"

// Exact pin mapping from your wiring diagram
const byte PIN_PS2_DAT = 15; // DI (with 10k pull-up to 3.3V)
const byte PIN_PS2_CMD = 16; // DO
const byte PIN_PS2_ATT = 17; // CS1
const byte PIN_PS2_CLK = 18; // CLK

PsxControllerBitBang<PIN_PS2_ATT, PIN_PS2_CMD, PIN_PS2_DAT, PIN_PS2_CLK> psx;
BleGamepad bleGamepad("PS1 BLE Controller", "Espressif", 100);

// Convert 0..255 PS1 axis (center 128) to signed -32767..32767 (center 0) with deadzone
int16_t formatAxis(byte val) {
  int diff = (int)val - 128;
  if (abs(diff) < 12) return 0; // Center deadzone to stop jitter/drift
  if (diff < -127) diff = -127;
  if (diff > 127) diff = 127;
  return (int16_t)(diff * 258); // Maps -127..127 -> -32766..32766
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
  psx.begin();

  BleGamepadConfiguration config;
  config.setAutoReport(false);
  config.setControllerType(CONTROLLER_TYPE_GAMEPAD);
  // Explicitly set signed -32767..32767 range (0 = dead center)
  config.setAxesMin(-32767);
  config.setAxesMax(32767);
  bleGamepad.begin(&config);
}

void loop() {
  if (!psx.read()) {
    delay(10);
    return;
  }

  // Software Switch: Hold SELECT + START + L1 + R1 to reboot back into Boot Menu
  if (psx.buttonPressed(PSB_SELECT) && psx.buttonPressed(PSB_START) &&
      psx.buttonPressed(PSB_L1) && psx.buttonPressed(PSB_R1)) {
    returnToBootMenu();
  }

  if (bleGamepad.isConnected()) {
    // Face & Shoulder Buttons
    psx.buttonPressed(PSB_CROSS)    ? bleGamepad.press(BUTTON_1) : bleGamepad.release(BUTTON_1);
    psx.buttonPressed(PSB_CIRCLE)   ? bleGamepad.press(BUTTON_2) : bleGamepad.release(BUTTON_2);
    psx.buttonPressed(PSB_SQUARE)   ? bleGamepad.press(BUTTON_3) : bleGamepad.release(BUTTON_3);
    psx.buttonPressed(PSB_TRIANGLE) ? bleGamepad.press(BUTTON_4) : bleGamepad.release(BUTTON_4);
    psx.buttonPressed(PSB_L1)       ? bleGamepad.press(BUTTON_5) : bleGamepad.release(BUTTON_5);
    psx.buttonPressed(PSB_R1)       ? bleGamepad.press(BUTTON_6) : bleGamepad.release(BUTTON_6);
    psx.buttonPressed(PSB_L2)       ? bleGamepad.press(BUTTON_7) : bleGamepad.release(BUTTON_7);
    psx.buttonPressed(PSB_R2)       ? bleGamepad.press(BUTTON_8) : bleGamepad.release(BUTTON_8);
    psx.buttonPressed(PSB_SELECT)   ? bleGamepad.press(BUTTON_9) : bleGamepad.release(BUTTON_9);
    psx.buttonPressed(PSB_START)    ? bleGamepad.press(BUTTON_10): bleGamepad.release(BUTTON_10);
    psx.buttonPressed(PSB_L3)       ? bleGamepad.press(BUTTON_11): bleGamepad.release(BUTTON_11);
    psx.buttonPressed(PSB_R3)       ? bleGamepad.press(BUTTON_12): bleGamepad.release(BUTTON_12);

    // D-Pad
    uint8_t hat = HAT_CENTERED;
    bool up = psx.buttonPressed(PSB_PAD_UP);
    bool down = psx.buttonPressed(PSB_PAD_DOWN);
    bool left = psx.buttonPressed(PSB_PAD_LEFT);
    bool right = psx.buttonPressed(PSB_PAD_RIGHT);

    if (up && right) hat = HAT_UP_RIGHT;
    else if (up && left) hat = HAT_UP_LEFT;
    else if (down && right) hat = HAT_DOWN_RIGHT;
    else if (down && left) hat = HAT_DOWN_LEFT;
    else if (up) hat = HAT_UP;
    else if (down) hat = HAT_DOWN;
    else if (left) hat = HAT_LEFT;
    else if (right) hat = HAT_RIGHT;
    bleGamepad.setHat1(hat);

    // Analog Sticks (centered at 0, with deadzone)
    byte lx, ly, rx, ry;
    if (psx.getLeftAnalog(lx, ly) && psx.getRightAnalog(rx, ry)) {
      bleGamepad.setLeftThumb(formatAxis(lx), formatAxis(ly));
      bleGamepad.setRightThumb(formatAxis(rx), formatAxis(ry));
    } else {
      bleGamepad.setLeftThumb(0, 0);
      bleGamepad.setRightThumb(0, 0);
    }

    bleGamepad.sendReport();
  }
  delay(10);
}
