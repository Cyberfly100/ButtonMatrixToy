#include "SettingsStorage.h"

#include <Arduino.h>

#include "SettingsCopy.h"

// References are to the SAM D5x/E5x data sheet (DS60001507) and its errata
// (DS80000748).

// The last two erase blocks of the flash, one per copy. platformio.ini limits
// the size of the firmware so that it cannot reach them. Nothing else may be
// stored in them, as saving erases all of a block.
static const uint32_t STORAGE_ADDRESS =
    FLASH_SIZE - SETTINGS_COPIES * NVMCTRL_BLOCK_SIZE;
static_assert(STORAGE_ADDRESS == 0x7C000, "Update the limit in platformio.ini");

// The smallest unit that can be written.
static const uint8_t QUAD_WORD = 4;  // in words
static_assert(SettingsCopy::WORDS % QUAD_WORD == 0, "Ends within a quad word");
static_assert(sizeof(SettingsCopy) <= NVMCTRL_BLOCK_SIZE,
              "Reaches into the next block");

static uint32_t addressOf(uint8_t place) {
  return STORAGE_ADDRESS + place * NVMCTRL_BLOCK_SIZE;
}

static void waitUntilReady() {
  while (!NVMCTRL->STATUS.bit.READY) {
  }
}

static void runCommand(uint16_t command) {
  waitUntilReady();
  NVMCTRL->CTRLB.reg = NVMCTRL_CTRLB_CMDEX_KEY | command;
  waitUntilReady();
}

// Returns something that is not valid if the copy cannot be read.
static SettingsCopy readCopy(uint8_t place) {
  const volatile uint32_t *const stored =
      reinterpret_cast<const volatile uint32_t *>(addressOf(place));
  SettingsCopy copy;

  // What an interrupted erase or write leaves is unpredictable (section
  // 25.6.13). Its error correction can fail, which sets a flag (section
  // 25.6.12.2). The data sheet does not say whether the read also fails on the
  // bus. That would stop the toy at every start, so bus faults are ignored
  // meanwhile: FAULTMASK raises the priority to that of a hard fault, where
  // BFHFNMIGN makes failed loads carry on (Cortex-M4 Devices Generic User
  // Guide, DUI 0553A, sections 2.1.3 and 4.3.7).
  // First, writes of other code have to be over, so that only the loads below
  // can set the flags.
  const uint32_t maskBefore = __get_FAULTMASK();
  __DSB();
  __set_FAULTMASK(1);
  const uint32_t controlBefore = SCB->CCR;
  SCB->CCR = controlBefore | SCB_CCR_BFHFNMIGN_Msk;
  SCB->CFSR = SCB_CFSR_BUSFAULTSR_Msk;  // cleared by writing ones
  __DSB();
  __ISB();

  for (uint8_t i = 0; i < SettingsCopy::WORDS; i++) copy.words[i] = stored[i];
  __DSB();
  const bool failed = SCB->CFSR & SCB_CFSR_BUSFAULTSR_Msk;
  SCB->CFSR = SCB_CFSR_BUSFAULTSR_Msk;

  SCB->CCR = controlBefore;
  __DSB();
  __ISB();
  __set_FAULTMASK(maskBefore);

  if (failed) copy = {};
  return copy;
}

static StoredSettings readStored() {
  const SettingsCopy copies[SETTINGS_COPIES] = {readCopy(0), readCopy(1)};
  return findNewest(copies);
}

Settings loadSettings() { return readStored().settings; }

void saveSettings(const Settings &settings) {
  const StoredSettings stored = readStored();
  const SettingsCopy copy = makeCopy(settings, stored.nextCounter);
  const uint32_t address = addressOf(stored.nextPlace);
  volatile uint32_t *const storage =
      reinterpret_cast<volatile uint32_t *>(address);

  // The processor's cache would keep showing the old contents, and could answer
  // the reads below (section 11.6.8.2).
  const bool cacheWasOn = CMCC->SR.bit.CSTS;
  CMCC->CTRL.reg = 0;
  while (CMCC->SR.bit.CSTS) {
  }

  // With the flash controller's own cache on, filling the page buffer can
  // corrupt reads, including of the running code (erratum 2.14.1).
  const uint16_t controlBefore = NVMCTRL->CTRLA.reg;
  waitUntilReady();
  NVMCTRL->CTRLA.reg = (controlBefore & ~NVMCTRL_CTRLA_WMODE_Msk) |
                       NVMCTRL_CTRLA_WMODE_MAN | NVMCTRL_CTRLA_CACHEDIS0 |
                       NVMCTRL_CTRLA_CACHEDIS1;
  // A left-over address error would block the commands (section 25.6.6).
  NVMCTRL->INTFLAG.reg = NVMCTRL_INTFLAG_ADDRE;

  // Always erased first, which also repairs the block if an earlier save was
  // interrupted (section 25.6.13). The other block keeps the latest copy.
  NVMCTRL->ADDR.reg = address;
  runCommand(NVMCTRL_CTRLB_CMD_EB);

  for (uint8_t i = 0; i < SettingsCopy::WORDS; i += QUAD_WORD) {
    runCommand(NVMCTRL_CTRLB_CMD_PBC);
    for (uint8_t j = i; j < i + QUAD_WORD; j++) storage[j] = copy.words[j];
    (void)storage[i];  // makes sure the writes have arrived (section 25.6.6.2)
    NVMCTRL->ADDR.reg = address + i * sizeof(uint32_t);
    runCommand(NVMCTRL_CTRLB_CMD_WQW);
  }

  NVMCTRL->CTRLA.reg = controlBefore;
  CMCC->MAINT0.reg = CMCC_MAINT0_INVALL;
  if (cacheWasOn) CMCC->CTRL.reg = CMCC_CTRL_CEN;
}
