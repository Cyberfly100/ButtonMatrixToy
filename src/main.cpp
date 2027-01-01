// The hardware layer: passes Key events and the time to the Toy, shows its frame
// on the lights, and keeps the chosen Mode through power loss.

#include <Adafruit_NeoTrellis.h>
#include <Arduino.h>

#include <Fade.h>
#include <Memory.h>
#include <Pairs.h>
#include <Simon.h>
#include <Snake.h>
#include <Spot.h>
#include <Toy.h>

#include "ModeStorage.h"

static const uint8_t BRIGHTNESS = 255;  // 255 is full
static const uint8_t INTERRUPT_PIN = 10;

// The ordered list of Modes. To add one, add it here.
static Fade fade;
static Snake snake;
static Simon simon;
static Spot spot;
static Pairs pairs;
static Memory memory;
static Mode *const MODES[] = {&fade, &snake, &simon, &spot, &pairs, &memory};
static const uint8_t MODE_COUNT = sizeof(MODES) / sizeof(MODES[0]);
static_assert(sizeof(MODES) / sizeof(MODES[0]) <= KEY_COUNT,
              "The Menu has one Key per Mode, so there can be at most 16");

static Adafruit_NeoTrellis trellis;

// A different number at every power-on, from the chip's random generator.
static uint32_t randomSeed32() {
  MCLK->APBCMASK.bit.TRNG_ = 1;
  TRNG->CTRLA.bit.ENABLE = 1;
  while (!TRNG->INTFLAG.bit.DATARDY) {
  }
  return TRNG->DATA.reg;
}

static Toy &toy() {
  static Toy instance(MODES, MODE_COUNT, randomSeed32());
  return instance;
}

static void onKeyEvent(keyEvent event) {
  // The library reports a press as a rising edge.
  if (event.bit.EDGE == SEESAW_KEYPAD_EDGE_RISING) {
    toy().keyPressed(event.bit.NUM, millis());
  } else if (event.bit.EDGE == SEESAW_KEYPAD_EDGE_FALLING) {
    toy().keyReleased(event.bit.NUM, millis());
  }
}

static uint8_t dimmed(uint8_t value) {
  return static_cast<uint16_t>(value) * BRIGHTNESS / 255;
}

// Sends only the Keys that changed, as each one takes time on the I2C bus.
static void showFrame(const Frame &frame, bool everyKey = false) {
  static Frame shown = {};
  bool changed = false;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const Color color = frame.keys[i];
    if (!everyKey && color == shown.keys[i]) continue;
    trellis.pixels.setPixelColor(i, dimmed(color.r), dimmed(color.g),
                                 dimmed(color.b));
    shown.keys[i] = color;
    changed = true;
  }
  if (changed) trellis.pixels.show();
}

void setup() {
  Serial.begin(115200);
  pinMode(INTERRUPT_PIN, INPUT);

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

  toy().start(millis(), loadMode());
  // The lights may still show something from before a reset.
  showFrame(toy().frame(), true);
}

void loop() {
  if (digitalRead(INTERRUPT_PIN) == LOW) trellis.read(false);
  toy().update(millis());
  showFrame(toy().frame());

  // After the lights, as this can take a fifth of a second.
  const uint8_t modeToSave = toy().takeSaveRequest();
  if (modeToSave != Toy::NO_MODE) saveMode(modeToSave);
}
