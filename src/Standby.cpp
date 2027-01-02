#include "Standby.h"

#include <Arduino.h>
#include <Wire.h>

// References are to the SAM D5x/E5x data sheet (DS60001507) and its errata
// (DS80000748).

// A computer that is awake sends a frame number every millisecond. This is long
// enough for the pauses while it gets to know the toy.
static const uint32_t COMPUTER_TIMEOUT_MS = 1000;

// More than the I2C bus takes to end a transfer.
static const uint32_t BUS_TIME_MS = 1;

// Far more than the PLL takes to start, which is well below a millisecond.
static const uint32_t PLL_ATTEMPTS = 100000;

// Standby must not be used on older chips (erratum 2.6.9). Revision A is 0, D
// is 3 and F is 5.
static const uint8_t FIRST_REVISION_WITH_STANDBY = 5;

static uint8_t wakePin;
static uint32_t wakeLine;  // its bit in the interrupt controller

static bool usbIsOn = true;  // the Arduino core starts it before setup()
static uint16_t lastFrameNumber = 0;
static uint32_t lastFrameAt = 0;

// The line stays low until the Key events are read, and would call this again
// and again until then.
static void onWakeLineLow() { EIC->INTENCLR.reg = wakeLine; }

void prepareStandby(uint8_t interruptPin) {
  wakePin = interruptPin;
  wakeLine = 1ul << g_APinDescription[interruptPin].ulExtInt;
  // A level and not an edge, as it is noticed without a clock (section 23.6.3),
  // and cannot be missed.
  attachInterrupt(interruptPin, onWakeLineLow, LOW);
  EIC->INTENCLR.reg = wakeLine;  // only needed during standby

  const bool hasStandby =
      DSU->DID.bit.REVISION >= FIRST_REVISION_WITH_STANDBY;
  const uint8_t mode = hasStandby ? PM_SLEEPCFG_SLEEPMODE_STANDBY_Val
                                  : PM_SLEEPCFG_SLEEPMODE_IDLE2_Val;
  PM->SLEEPCFG.reg = PM_SLEEPCFG_SLEEPMODE(mode);
  // The write arrives late (section 18.6.3.3).
  while (PM->SLEEPCFG.bit.SLEEPMODE != mode) {
  }
}

static bool computerIsAwake() {
  if (!usbIsOn) return false;
  const uint16_t frameNumber = USB->DEVICE.FNUM.bit.FNUM;
  if (frameNumber != lastFrameNumber) {
    lastFrameNumber = frameNumber;
    lastFrameAt = millis();
  }
  return millis() - lastFrameAt < COMPUTER_TIMEOUT_MS;
}

void keepUsbOn() {
  // So that the toy always looks for a computer for the full time once it is
  // asleep. The frame number may be the same as last time by chance.
  lastFrameAt = millis();
  if (usbIsOn) return;
  USBDevice.init();
  USBDevice.attach();
  usbIsOn = true;
}

// Left on, it would keep its clock running during standby, and USBDevice has no
// way to change that while it is on (section 38.7.1). The computer also has to
// see the toy go, so that it gets to know it again afterwards.
static void switchUsbOff() {
  if (!usbIsOn) return;
  USBDevice.detach();
  USBDevice.end();
  usbIsOn = false;
}

static void setProcessorClock(uint32_t source) {
  GCLK->GENCTRL[0].reg =
      GCLK_GENCTRL_SRC(source) | GCLK_GENCTRL_IDC | GCLK_GENCTRL_GENEN;
  while (GCLK->SYNCBUSY.bit.GENCTRL0) {
  }
}

static void stopPll() {
  OSCCTRL->Dpll[0].DPLLCTRLA.reg = 0;
  while (OSCCTRL->Dpll[0].DPLLSYNCBUSY.bit.ENABLE) {
  }
}

// Returns whether it runs. Its settings are still those of the Arduino core.
static bool startPll() {
  OSCCTRL->Dpll[0].DPLLCTRLA.reg = OSCCTRL_DPLLCTRLA_ENABLE;
  for (uint32_t i = 0; i < PLL_ATTEMPTS; i++) {
    if (OSCCTRL->Dpll[0].DPLLSTATUS.bit.CLKRDY &&
        OSCCTRL->Dpll[0].DPLLSTATUS.bit.LOCK) {
      return true;
    }
  }
  return false;
}

// With interrupts masked, so millis() stands still and nothing may wait for it.
static void stopProcessorUntilLineIsLow() {
  __disable_irq();
  // Its next tick would end standby at once.
  SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;

  // The Arduino core lets the PLL pass its clock on before it is stable, as the
  // workaround for erratum 2.13.1. After standby, the processor would run on
  // that, so it uses the 48 MHz oscillator until the PLL is ready.
  setProcessorClock(GCLK_GENCTRL_SRC_DFLL_Val);
  stopPll();

  // From here on, a low line makes the interrupt pending. That ends WFI, or
  // keeps it from starting, even though interrupts are masked (Cortex-M4
  // Devices Generic User Guide, DUI 0553A, section 2.5). So a press cannot slip
  // through between looking at the line and WFI.
  EIC->INTFLAG.reg = wakeLine;
  EIC->INTENSET.reg = wakeLine;
  if (digitalRead(wakePin) == HIGH) {
    __DSB();
    // Once only. If something else ends it, loop() simply comes back here.
    __WFI();
    __ISB();
  }
  EIC->INTENCLR.reg = wakeLine;

  // If the PLL should ever fail, the toy goes on slowly instead of hanging.
  if (startPll()) setProcessorClock(GCLK_GENCTRL_SRC_DPLL0_Val);

  SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
  __enable_irq();
}

void standByUnlessComputerIsAwake() {
  if (computerIsAwake() || digitalRead(wakePin) == LOW) return;
  // Not ready right after power-up (section 18.6.3.3).
  if (!PM->INTFLAG.bit.SLEEPRDY) return;

  switchUsbOff();
  // Would draw too much current if left on (erratum 2.6.7). Its last transfer,
  // which may be the dark lights, has to be over.
  delay(BUS_TIME_MS);
  Wire.end();
  stopProcessorUntilLineIsLow();
  Wire.begin();
}
