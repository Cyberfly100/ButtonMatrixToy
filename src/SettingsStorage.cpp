#include "SettingsStorage.h"

#include <Arduino.h>

// References are to the SAM D5x/E5x data sheet (DS60001507) and its errata
// (DS80000748).

// The last erase block of the flash. platformio.ini limits the size of the
// firmware so that it cannot reach it. Nothing else may be stored in it, as
// saving erases all of it.
static const uint32_t STORAGE_ADDRESS = FLASH_SIZE - NVMCTRL_BLOCK_SIZE;
static_assert(STORAGE_ADDRESS == 0x7E000, "Update the limit in platformio.ini");

// One quad word, the smallest unit that can be written: the marker, the
// Settings, their complement and the marker again. Blank or half-written flash
// does not look like this. The Settings are the Mode number in the lowest byte
// and the level of Brightness in the next. Earlier firmware saved only the Mode,
// which reads as no saved Brightness.
static const uint32_t MARKER = 0x4D6F6465;

static volatile uint32_t *const storage =
    reinterpret_cast<volatile uint32_t *>(STORAGE_ADDRESS);

static void waitUntilReady() {
  while (!NVMCTRL->STATUS.bit.READY) {
  }
}

static void runCommand(uint16_t command) {
  waitUntilReady();
  NVMCTRL->CTRLB.reg = NVMCTRL_CTRLB_CMDEX_KEY | command;
  waitUntilReady();
}

Settings loadSettings() {
  const uint32_t packed = storage[1];
  const bool valid = storage[0] == MARKER && storage[2] == ~packed &&
                     storage[3] == MARKER && packed <= UINT16_MAX;
  if (!valid) return {Toy::NO_MODE, Toy::NO_BRIGHTNESS};
  return {static_cast<uint8_t>(packed), static_cast<uint8_t>(packed >> 8)};
}

void saveSettings(const Settings &settings) {
  const uint32_t packed = settings.mode | settings.brightness << 8;

  // The processor's cache would keep showing the old contents, and could answer
  // the read below (section 11.6.8.2).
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
  // interrupted (section 25.6.13).
  NVMCTRL->ADDR.reg = STORAGE_ADDRESS;
  runCommand(NVMCTRL_CTRLB_CMD_EB);

  runCommand(NVMCTRL_CTRLB_CMD_PBC);
  storage[0] = MARKER;
  storage[1] = packed;
  storage[2] = ~packed;
  storage[3] = MARKER;
  (void)storage[0];  // makes sure the writes have arrived (section 25.6.6.2)
  NVMCTRL->ADDR.reg = STORAGE_ADDRESS;
  runCommand(NVMCTRL_CTRLB_CMD_WQW);

  NVMCTRL->CTRLA.reg = controlBefore;
  CMCC->MAINT0.reg = CMCC_MAINT0_INVALL;
  if (cacheWasOn) CMCC->CTRL.reg = CMCC_CTRL_CEN;
}
