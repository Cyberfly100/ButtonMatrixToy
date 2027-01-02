// The hardware layer: passes Key events and the time to the Toy, shows its frame
// on the lights, keeps the Settings through power loss, and saves power during
// Sleep.

#include <Adafruit_NeoPixel.h>
#include <Adafruit_NeoTrellis.h>
#include <Arduino.h>

#include <Brightness.h>
#include <ModeList.h>
#include <Settings.h>
#include <Toy.h>

#include "SettingsStorage.h"
#include "Standby.h"

static const uint8_t INTERRUPT_PIN = 10;

static ModeList modeList;

static Adafruit_NeoTrellis trellis;

// A different number at every power-on, from the chip's random generator.
static uint32_t randomSeed32() {
  MCLK->APBCMASK.bit.TRNG_ = 1;
  TRNG->CTRLA.bit.ENABLE = 1;
  while (!TRNG->INTFLAG.bit.DATARDY) {
  }
  const uint32_t seed = TRNG->DATA.reg;
  // Not needed again, so it need not use power. Takes two writes to switch off
  // (erratum 2.25.1 of the SAM D5x/E5x, DS80000748).
  TRNG->CTRLA.bit.ENABLE = 0;
  TRNG->CTRLA.bit.ENABLE = 0;
  MCLK->APBCMASK.bit.TRNG_ = 0;
  return seed;
}

static Toy &toy() {
  static Toy instance(modeList.modes(), ModeList::COUNT, randomSeed32());
  return instance;
}

// The light on the microcontroller's own board, which the bootloader may leave
// on.
static void switchOffOnboardLight() {
  // Lives on, as it would let go of the pin otherwise.
  // Sends enough for two lights, as the library may cut the first bit too short
  // to be seen, and the light only changes once it has all of its bits.
  static Adafruit_NeoPixel light(2, PIN_NEOPIXEL);
  light.begin();
  // The pin was floating until now. Being low for a while makes the light
  // forget anything it took for the start of a color.
  delay(1);
  light.show();  // dark, as no color was set
}

static void onKeyEvent(keyEvent event) {
  // The library reports a press as a rising edge.
  if (event.bit.EDGE == SEESAW_KEYPAD_EDGE_RISING) {
    toy().keyPressed(event.bit.NUM, millis());
  } else if (event.bit.EDGE == SEESAW_KEYPAD_EDGE_FALLING) {
    toy().keyReleased(event.bit.NUM, millis());
  }
}

// Sends only the Keys that changed, as each one takes time on the I2C bus.
static void showFrame(bool everyKey = false) {
  static Frame shown = {};
  bool changed = false;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const Color color = scaled(toy().frame().keys[i], toy().brightness());
    if (!everyKey && color == shown.keys[i]) continue;
    trellis.pixels.setPixelColor(i, color.r, color.g, color.b);
    shown.keys[i] = color;
    changed = true;
  }
  if (changed) trellis.pixels.show();
}

void setup() {
  Serial.begin(115200);
  pinMode(INTERRUPT_PIN, INPUT);
  switchOffOnboardLight();

  if (!trellis.begin()) {
    // Repeated, so that it is seen whenever the serial monitor is opened.
    while (true) {
      Serial.println(
          "NeoTrellis button board not found. Check its wiring and power.");
      delay(1000);
    }
  }

  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    trellis.activateKey(i, SEESAW_KEYPAD_EDGE_RISING);
    trellis.activateKey(i, SEESAW_KEYPAD_EDGE_FALLING);
    trellis.registerCallback(i, onKeyEvent);
  }

  prepareStandby(INTERRUPT_PIN);

  toy().start(millis(), loadSettings());
  toy().turnOnSleep();
  // The lights may still show something from before a reset.
  showFrame(true);
}

void loop() {
  if (digitalRead(INTERRUPT_PIN) == LOW) trellis.read(false);
  toy().update(millis());
  showFrame();

  // After the lights, as this can take a fifth of a second.
  Settings toSave;
  if (toy().takeSaveRequest(toSave)) saveSettings(toSave);

  // Also after the lights, so that they are back at once when the toy wakes.
  if (!toy().isAsleep()) {
    keepUsbOn();
  } else if (toy().canStandStill()) {
    standByUnlessComputerIsAwake();
  }
}
