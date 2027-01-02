#include <SettingsCopy.h>
#include <string.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

// Bytes are written out in the order in which the board has them in its flash.
// Like the board, this computer has to keep the lowest byte of a word first.
static const uint8_t COPY_BYTES = sizeof(SettingsCopy);
static const uint16_t COPY_BITS = COPY_BYTES * 8;
static const uint8_t EARLIER_BYTES = 16;
static const uint8_t BLANK = 0xFF;  // what erased flash reads as

static const Settings NOTHING = {Toy::NO_MODE, Toy::NO_BRIGHTNESS, {}};
static const Settings OLDER = {
    4, 1, {0, 9, 7, 3, 0, 12, 0, 1, 30, 0, 2, 0}};
static const Settings NEWER = {
    11, 3, {0, 32, 7, 21, 0, 255, 18, 1, 9, 0, 64, 5}};

// NEWER with the counter 0x0A0B0C0D. The last four bytes are the checksum of
// the others, from Python's zlib.crc32.
static const uint8_t NEWER_BYTES[COPY_BYTES] = {
    0x72, 0x6F, 0x63, 0x53,  // the marker
    0x0D, 0x0C, 0x0B, 0x0A,  // the counter
    11,   0,    0,    0,     // the Mode
    3,    0,    0,    0,     // the Brightness
    0,    32,   7,    21,    // the Best Scores of Modes 1 to 4
    0,    255,  18,   1,     // 5 to 8
    9,    0,    64,   5,     // 9 to 12
    0xCC, 0xCB, 0x2E, 0x5C};

// What the first firmware that saved anything wrote for Mode 1, as of commit
// b73865f: the marker, the Mode, its complement and the marker.
static const uint8_t ONLY_MODE_BYTES[EARLIER_BYTES] = {
    0x65, 0x64, 0x6F, 0x4D, 0x01, 0x00, 0x00, 0x00,
    0xFE, 0xFF, 0xFF, 0xFF, 0x65, 0x64, 0x6F, 0x4D};
static const Settings ONLY_MODE = {1, Toy::NO_BRIGHTNESS, {}};

// The same for Mode 6 and the second level of Brightness, as of commit 490ab19.
static const uint8_t WITH_BRIGHTNESS_BYTES[EARLIER_BYTES] = {
    0x65, 0x64, 0x6F, 0x4D, 0x06, 0x02, 0x00, 0x00,
    0xF9, 0xFD, 0xFF, 0xFF, 0x65, 0x64, 0x6F, 0x4D};
static const Settings WITH_BRIGHTNESS = {6, 2, {}};

// The part of the flash that has the copies, blank at first.
struct Flash {
  SettingsCopy copies[SETTINGS_COPIES];

  Flash() { memset(copies, BLANK, sizeof(copies)); }

  // As earlier firmware left it, which used only the last place.
  explicit Flash(const uint8_t (&earlier)[EARLIER_BYTES]) : Flash() {
    memcpy(bytesAt(1), earlier, EARLIER_BYTES);
  }

  uint8_t *bytesAt(uint8_t place) {
    return reinterpret_cast<uint8_t *>(copies[place].words);
  }

  void flipBit(uint8_t place, uint16_t bit) {
    bytesAt(place)[bit / 8] ^= 1 << bit % 8;
  }

  // Erases the rest of a copy, as if the power was cut while it was written.
  void keepOnly(uint8_t bytes, uint8_t place) {
    memset(bytesAt(place) + bytes, BLANK, COPY_BYTES - bytes);
  }

  // Saves as the board does and returns the place.
  uint8_t save(const Settings &settings) {
    const StoredSettings stored = findNewest(copies);
    TEST_ASSERT_LESS_THAN_UINT8(SETTINGS_COPIES, stored.nextPlace);
    copies[stored.nextPlace] = makeCopy(settings, stored.nextCounter);
    return stored.nextPlace;
  }
};

static void assertStored(const Settings &expected, const Flash &flash) {
  const Settings settings = findNewest(flash.copies).settings;
  TEST_ASSERT_EQUAL_UINT8(expected.mode, settings.mode);
  TEST_ASSERT_EQUAL_UINT8(expected.brightness, settings.brightness);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected.bestScores, settings.bestScores,
                                Settings::BEST_SCORES);
}

// OLDER and NEWER, with NEWER in the given place.
static Flash flashWithBoth(uint8_t newerPlace, uint32_t olderCounter = 41) {
  Flash flash;
  flash.copies[1 - newerPlace] = makeCopy(OLDER, olderCounter);
  flash.copies[newerPlace] = makeCopy(NEWER, olderCounter + 1);
  return flash;
}

void test_a_copy_has_exactly_the_expected_bytes() {
  const SettingsCopy copy = makeCopy(NEWER, 0x0A0B0C0D);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(NEWER_BYTES, copy.words, COPY_BYTES);
}

void test_the_expected_bytes_are_read_in_either_place() {
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    Flash flash;
    memcpy(flash.bytesAt(place), NEWER_BYTES, COPY_BYTES);
    assertStored(NEWER, flash);
    const StoredSettings stored = findNewest(flash.copies);
    TEST_ASSERT_EQUAL_UINT8(1 - place, stored.nextPlace);
    TEST_ASSERT_EQUAL_HEX32(0x0A0B0C0E, stored.nextCounter);
  }
}

void test_every_mode_and_brightness_comes_back() {
  Flash flash;
  for (uint8_t mode = Toy::NO_MODE; mode <= Toy::MODE_LIMIT; mode++) {
    for (uint8_t level = Toy::NO_BRIGHTNESS; level <= Toy::BRIGHTNESS_LEVELS;
         level++) {
      Settings settings = NEWER;
      settings.mode = mode;
      settings.brightness = level;
      flash.save(settings);
      assertStored(settings, flash);
    }
  }
}

void test_every_best_score_of_every_mode_comes_back() {
  Flash flash;
  for (uint8_t i = 0; i < Settings::BEST_SCORES; i++) {
    for (uint16_t score = 0; score <= UINT8_MAX; score++) {
      Settings settings = NEWER;
      settings.bestScores[i] = score;
      flash.save(settings);
      assertStored(settings, flash);
    }
  }
}

void test_the_newer_copy_counts_and_the_older_one_is_replaced() {
  // The last ones are where the counter, or its sign, wraps around.
  const uint32_t olderCounters[] = {0, 41, INT32_MAX, UINT32_MAX - 1,
                                    UINT32_MAX};
  for (uint32_t olderCounter : olderCounters) {
    for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
      Flash flash = flashWithBoth(place, olderCounter);
      assertStored(NEWER, flash);
      TEST_ASSERT_EQUAL_UINT8(1 - place, flash.save(OLDER));
      assertStored(OLDER, flash);
      TEST_ASSERT_EQUAL_UINT8(place, flash.save(NEWER));
      assertStored(NEWER, flash);
    }
  }
}

void test_a_blank_or_half_written_copy_does_not_count() {
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    for (uint8_t written = 0; written < COPY_BYTES; written++) {
      Flash flash = flashWithBoth(place);
      flash.keepOnly(written, place);
      assertStored(OLDER, flash);
      TEST_ASSERT_EQUAL_UINT8(place, flash.save(NEWER));
      assertStored(NEWER, flash);
    }
  }
}

// The board passes on zeros for a copy that it cannot read. As the counter
// wraps around here, they would be the newer copy.
void test_a_copy_of_zeros_does_not_count() {
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    Flash flash = flashWithBoth(place, UINT32_MAX);
    flash.copies[place] = {};
    assertStored(OLDER, flash);
    TEST_ASSERT_EQUAL_UINT8(place, flash.save(NEWER));
    assertStored(NEWER, flash);
  }
}

void test_a_copy_with_any_flipped_bit_does_not_count() {
  for (uint8_t newerPlace = 0; newerPlace < SETTINGS_COPIES; newerPlace++) {
    for (uint8_t damaged = 0; damaged < SETTINGS_COPIES; damaged++) {
      for (uint16_t bit = 0; bit < COPY_BITS; bit++) {
        Flash flash = flashWithBoth(newerPlace);
        flash.flipBit(damaged, bit);
        assertStored(damaged == newerPlace ? OLDER : NEWER, flash);
        TEST_ASSERT_EQUAL_UINT8(damaged, flash.save(ONLY_MODE));
        assertStored(ONLY_MODE, flash);
      }
    }
  }
}

void test_without_a_valid_copy_there_are_no_settings() {
  Flash blank;
  assertStored(NOTHING, blank);
  blank.save(NEWER);
  assertStored(NEWER, blank);

  Flash zeros;
  memset(zeros.copies, 0, sizeof(zeros.copies));
  assertStored(NOTHING, zeros);

  for (uint16_t bit = 0; bit < COPY_BITS; bit++) {
    Flash damaged = flashWithBoth(1);
    damaged.flipBit(0, bit);
    damaged.flipBit(1, COPY_BITS - 1 - bit);
    assertStored(NOTHING, damaged);
  }

  for (uint8_t written = 0; written < COPY_BYTES; written++) {
    Flash interrupted;
    interrupted.keepOnly(written, interrupted.save(NEWER));
    assertStored(NOTHING, interrupted);
  }
}

void test_what_earlier_firmware_saved_is_read() {
  assertStored(ONLY_MODE, Flash(ONLY_MODE_BYTES));
  assertStored(WITH_BRIGHTNESS, Flash(WITH_BRIGHTNESS_BYTES));
}

void test_what_earlier_firmware_saved_does_not_count_with_a_flipped_bit() {
  for (uint16_t bit = 0; bit < EARLIER_BYTES * 8; bit++) {
    Flash onlyMode(ONLY_MODE_BYTES);
    onlyMode.flipBit(1, bit);
    assertStored(NOTHING, onlyMode);

    Flash withBrightness(WITH_BRIGHTNESS_BYTES);
    withBrightness.flipBit(1, bit);
    assertStored(NOTHING, withBrightness);
  }
}

static void checkEarlierStaysUntilTheFirstCopyIsComplete(
    const uint8_t (&earlier)[EARLIER_BYTES], const Settings &expected) {
  for (uint8_t written = 0; written < COPY_BYTES; written++) {
    Flash flash(earlier);
    const uint8_t place = flash.save(NEWER);
    TEST_ASSERT_EQUAL_UINT8(0, place);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(earlier, flash.bytesAt(1), EARLIER_BYTES);
    flash.keepOnly(written, place);
    assertStored(expected, flash);

    // The next attempt must not touch it either.
    TEST_ASSERT_EQUAL_UINT8(0, flash.save(NEWER));
    assertStored(NEWER, flash);
    // Only now is it no longer needed.
    TEST_ASSERT_EQUAL_UINT8(1, flash.save(OLDER));
    assertStored(OLDER, flash);
  }
}

void test_what_earlier_firmware_saved_stays_until_the_first_copy_is_complete() {
  checkEarlierStaysUntilTheFirstCopyIsComplete(ONLY_MODE_BYTES, ONLY_MODE);
  checkEarlierStaysUntilTheFirstCopyIsComplete(WITH_BRIGHTNESS_BYTES,
                                               WITH_BRIGHTNESS);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_copy_has_exactly_the_expected_bytes);
  RUN_TEST(test_the_expected_bytes_are_read_in_either_place);
  RUN_TEST(test_every_mode_and_brightness_comes_back);
  RUN_TEST(test_every_best_score_of_every_mode_comes_back);
  RUN_TEST(test_the_newer_copy_counts_and_the_older_one_is_replaced);
  RUN_TEST(test_a_blank_or_half_written_copy_does_not_count);
  RUN_TEST(test_a_copy_of_zeros_does_not_count);
  RUN_TEST(test_a_copy_with_any_flipped_bit_does_not_count);
  RUN_TEST(test_without_a_valid_copy_there_are_no_settings);
  RUN_TEST(test_what_earlier_firmware_saved_is_read);
  RUN_TEST(test_what_earlier_firmware_saved_does_not_count_with_a_flipped_bit);
  RUN_TEST(
      test_what_earlier_firmware_saved_stays_until_the_first_copy_is_complete);
  return UNITY_END();
}
