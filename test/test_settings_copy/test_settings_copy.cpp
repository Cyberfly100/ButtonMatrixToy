#include <SettingsCopy.h>
#include <Toy.h>
#include <string.h>
#include <unity.h>

#include <initializer_list>

void setUp() {}
void tearDown() {}

// Bytes are written out in the order in which the board has them in its flash.
// Like the board, this computer has to keep the lowest byte of a word first.
static const uint8_t COPY_BYTES = sizeof(SettingsCopy);
static const uint16_t COPY_BITS = COPY_BYTES * 8;
static const uint8_t EARLIER_BYTES = 16;
static const uint8_t WITHOUT_PICTURE_BYTES = 32;
static const uint8_t BLANK = 0xFF;  // what erased flash reads as

// For earlier firmware, which did not save the rest.
static Settings onlySaved(uint8_t mode, uint8_t brightness) {
  Settings saved = NOTHING_SAVED;
  saved.mode = mode;
  saved.brightness = brightness;
  return saved;
}

static const Settings OLDER = {
    4,
    1,
    {0, 9, 7, 3, 0, 12, 0, 1, 30, 0, 2, 0},
    {{0, 8, 0, 1, 2, 2, 0, 0, 7, 0, 3, 3, 0, 5, 6, 0}}};
static const Settings NEWER = {
    11,
    3,
    {0, 32, 7, 21, 0, 255, 18, 1, 9, 0, 64, 5},
    {{1, 0, 2, 8, 0, 3, 0, 0, 4, 5, 0, 6, 7, 0, 0, 8}}};

// NEWER with the counter 0x0A0B0C0D. Here and below, the last four bytes are
// the checksum of the others, from Python's zlib.crc32.
static const uint8_t NEWER_BYTES[COPY_BYTES] = {
    0x74, 0x63, 0x69, 0x50,  // the marker
    0x0D, 0x0C, 0x0B, 0x0A,  // the counter
    11,   0,    0,    0,     // the Mode
    3,    0,    0,    0,     // the Brightness
    0,    32,   7,    21,    // the Best Scores of Modes 1 to 4
    0,    255,  18,   1,     // 5 to 8
    9,    0,    64,   5,     // 9 to 12
    0,    0,    0,    0,     // not used yet
    0,    0,    0,    0,
    0,    0,    0,    0,
    0,    0,    0,    0,
    1,    0,    2,    8,     // the Picture, row by row
    0,    3,    0,    0,
    4,    5,    0,    6,
    7,    0,    0,    8,
    0x8F, 0x3D, 0x98, 0xA8};

// What the first firmware that saved anything wrote for Mode 1, as of commit
// b73865f: the marker, the Mode, its complement and the marker.
static const uint8_t ONLY_MODE_BYTES[EARLIER_BYTES] = {
    0x65, 0x64, 0x6F, 0x4D, 0x01, 0x00, 0x00, 0x00,
    0xFE, 0xFF, 0xFF, 0xFF, 0x65, 0x64, 0x6F, 0x4D};
static const Settings ONLY_MODE = onlySaved(1, Toy::NO_BRIGHTNESS);

// The same for Mode 6 and the second level of Brightness, as of commit 490ab19.
static const uint8_t WITH_BRIGHTNESS_BYTES[EARLIER_BYTES] = {
    0x65, 0x64, 0x6F, 0x4D, 0x06, 0x02, 0x00, 0x00,
    0xF9, 0xFD, 0xFF, 0xFF, 0x65, 0x64, 0x6F, 0x4D};
static const Settings WITH_BRIGHTNESS = onlySaved(6, 2);

// What firmware saved before it kept the Picture, as of commit 1dfec83: as
// today up to the Best Scores, but with another marker, and then the checksum.
// It already used both places. This is OLDER with the counter 0x0A0B0C0C.
static const uint8_t OLDER_WITHOUT_PICTURE_BYTES[WITHOUT_PICTURE_BYTES] = {
    0x72, 0x6F, 0x63, 0x53, 0x0C, 0x0C, 0x0B, 0x0A, 0x04, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x09, 0x07, 0x03, 0x00, 0x0C, 0x00, 0x01,
    0x1E, 0x00, 0x02, 0x00, 0xFA, 0x44, 0x5C, 0x60};
static const Settings OLDER_WITHOUT_PICTURE = {
    4, 1, {0, 9, 7, 3, 0, 12, 0, 1, 30, 0, 2, 0}, {}};
// NEWER with the counter 0x0A0B0C0D.
static const uint8_t NEWER_WITHOUT_PICTURE_BYTES[WITHOUT_PICTURE_BYTES] = {
    0x72, 0x6F, 0x63, 0x53, 0x0D, 0x0C, 0x0B, 0x0A, 0x0B, 0x00, 0x00, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x20, 0x07, 0x15, 0x00, 0xFF, 0x12, 0x01,
    0x09, 0x00, 0x40, 0x05, 0xCC, 0xCB, 0x2E, 0x5C};
static const Settings NEWER_WITHOUT_PICTURE = {
    11, 3, {0, 32, 7, 21, 0, 255, 18, 1, 9, 0, 64, 5}, {}};
// The same with the last counter before it wraps around.
static const uint8_t LAST_COUNTER_BYTES[WITHOUT_PICTURE_BYTES] = {
    0x72, 0x6F, 0x63, 0x53, 0xFF, 0xFF, 0xFF, 0xFF, 0x0B, 0x00, 0x00, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x20, 0x07, 0x15, 0x00, 0xFF, 0x12, 0x01,
    0x09, 0x00, 0x40, 0x05, 0x2B, 0x58, 0xD6, 0x7B};

// The part of the flash that has the copies, blank at first.
struct Flash {
  SettingsCopy copies[SETTINGS_COPIES];

  Flash() { memset(copies, BLANK, sizeof(copies)); }

  // As earlier firmware left it, which used only the last place.
  explicit Flash(const uint8_t (&earlier)[EARLIER_BYTES]) : Flash() {
    memcpy(bytesAt(1), earlier, EARLIER_BYTES);
  }

  // Overwrites the start of a place, and leaves the rest as it is.
  template <uint8_t COUNT>
  void put(const uint8_t (&bytes)[COUNT], uint8_t place) {
    memcpy(bytesAt(place), bytes, COUNT);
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
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected.picture.keys, settings.picture.keys,
                                KEY_COUNT);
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

// Later firmware may save more Best Scores there.
void test_a_copy_is_read_whatever_is_in_the_unused_bytes() {
  // As NEWER_BYTES, except for those and the checksum.
  static const uint8_t WITH_MORE_BYTES[COPY_BYTES] = {
      0x74, 0x63, 0x69, 0x50, 0x0D, 0x0C, 0x0B, 0x0A, 0x0B, 0x00, 0x00, 0x00,
      0x03, 0x00, 0x00, 0x00, 0x00, 0x20, 0x07, 0x15, 0x00, 0xFF, 0x12, 0x01,
      0x09, 0x00, 0x40, 0x05, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
      0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0xFF, 0x01, 0x00, 0x02, 0x08,
      0x00, 0x03, 0x00, 0x00, 0x04, 0x05, 0x00, 0x06, 0x07, 0x00, 0x00, 0x08,
      0xB7, 0xDF, 0x6F, 0xDD};
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    Flash flash;
    flash.copies[1 - place] = makeCopy(OLDER, 0x0A0B0C0C);
    flash.put(WITH_MORE_BYTES, place);
    assertStored(NEWER, flash);
    TEST_ASSERT_EQUAL_UINT8(1 - place, findNewest(flash.copies).nextPlace);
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

void test_every_color_of_every_key_comes_back() {
  Flash flash;
  for (uint8_t key = 0; key < KEY_COUNT; key++) {
    for (uint8_t color = Picture::DARK; color <= Picture::COLORS; color++) {
      Settings settings = NEWER;
      settings.picture.keys[key] = color;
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
  assertStored(NOTHING_SAVED, blank);
  blank.save(NEWER);
  assertStored(NEWER, blank);

  Flash zeros;
  memset(zeros.copies, 0, sizeof(zeros.copies));
  assertStored(NOTHING_SAVED, zeros);

  for (uint16_t bit = 0; bit < COPY_BITS; bit++) {
    Flash damaged = flashWithBoth(1);
    damaged.flipBit(0, bit);
    damaged.flipBit(1, COPY_BITS - 1 - bit);
    assertStored(NOTHING_SAVED, damaged);
  }

  for (uint8_t written = 0; written < COPY_BYTES; written++) {
    Flash interrupted;
    interrupted.keepOnly(written, interrupted.save(NEWER));
    assertStored(NOTHING_SAVED, interrupted);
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
    assertStored(NOTHING_SAVED, onlyMode);

    Flash withBrightness(WITH_BRIGHTNESS_BYTES);
    withBrightness.flipBit(1, bit);
    assertStored(NOTHING_SAVED, withBrightness);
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

// The two copies of firmware without the Picture, with the newer one in the
// given place.
static Flash flashWithoutPicture(uint8_t newerPlace) {
  Flash flash;
  flash.put(OLDER_WITHOUT_PICTURE_BYTES, 1 - newerPlace);
  flash.put(NEWER_WITHOUT_PICTURE_BYTES, newerPlace);
  return flash;
}

void test_copies_without_a_picture_are_read_in_either_place() {
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    Flash single;
    single.put(NEWER_WITHOUT_PICTURE_BYTES, place);
    for (const Flash &flash : {single, flashWithoutPicture(place)}) {
      assertStored(NEWER_WITHOUT_PICTURE, flash);
      const StoredSettings stored = findNewest(flash.copies);
      TEST_ASSERT_EQUAL_UINT8(1 - place, stored.nextPlace);
      TEST_ASSERT_EQUAL_HEX32(0x0A0B0C0E, stored.nextCounter);
    }
  }
}

void test_a_copy_without_a_picture_does_not_count_with_a_flipped_bit() {
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    for (uint16_t bit = 0; bit < WITHOUT_PICTURE_BYTES * 8; bit++) {
      Flash single;
      single.put(NEWER_WITHOUT_PICTURE_BYTES, place);
      single.flipBit(place, bit);
      assertStored(NOTHING_SAVED, single);

      Flash newerDamaged = flashWithoutPicture(place);
      newerDamaged.flipBit(place, bit);
      assertStored(OLDER_WITHOUT_PICTURE, newerDamaged);
      TEST_ASSERT_EQUAL_UINT8(place, newerDamaged.save(NEWER));
      assertStored(NEWER, newerDamaged);

      Flash olderDamaged = flashWithoutPicture(place);
      olderDamaged.flipBit(1 - place, bit);
      assertStored(NEWER_WITHOUT_PICTURE, olderDamaged);
    }
  }
}

// Checks that the first save, when interrupted at any moment, leaves the newest
// copy without a Picture, which is in the given place, and that saving goes on
// from there.
static void checkStaysUntilTheFirstSaveIsComplete(const Flash &before,
                                                  uint8_t newestPlace) {
  const uint8_t target = 1 - newestPlace;
  for (uint8_t cutAt = 0; cutAt < 2 * COPY_BYTES; cutAt++) {
    Flash flash = before;
    if (cutAt < COPY_BYTES) {
      flash.keepOnly(cutAt, target);  // while the old copy was erased
    } else {
      TEST_ASSERT_EQUAL_UINT8(target, flash.save(NEWER));
      flash.keepOnly(cutAt - COPY_BYTES, target);
    }
    TEST_ASSERT_EQUAL_HEX8_ARRAY(NEWER_WITHOUT_PICTURE_BYTES,
                                 flash.bytesAt(newestPlace),
                                 WITHOUT_PICTURE_BYTES);
    assertStored(NEWER_WITHOUT_PICTURE, flash);

    // The next attempt must not touch it either.
    TEST_ASSERT_EQUAL_UINT8(target, flash.save(NEWER));
    assertStored(NEWER, flash);

    // Only now is it no longer needed.
    TEST_ASSERT_EQUAL_UINT8(newestPlace, flash.save(OLDER));
    assertStored(OLDER, flash);
    flash.keepOnly(cutAt % COPY_BYTES, newestPlace);
    assertStored(NEWER, flash);
  }
}

void test_copies_without_a_picture_stay_until_the_first_save_is_complete() {
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    Flash single;
    single.put(NEWER_WITHOUT_PICTURE_BYTES, place);
    checkStaysUntilTheFirstSaveIsComplete(single, place);
    checkStaysUntilTheFirstSaveIsComplete(flashWithoutPicture(place), place);
  }
}

void test_the_newer_copy_counts_whether_or_not_it_has_a_picture() {
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    Flash flash;
    flash.put(NEWER_WITHOUT_PICTURE_BYTES, place);
    flash.copies[1 - place] = makeCopy(OLDER, 0x0A0B0C0E);
    assertStored(OLDER, flash);
    TEST_ASSERT_EQUAL_UINT8(place, findNewest(flash.copies).nextPlace);

    // As if the earlier firmware had been put back on the toy for a while.
    flash.copies[1 - place] = makeCopy(OLDER, 0x0A0B0C0C);
    assertStored(NEWER_WITHOUT_PICTURE, flash);
    TEST_ASSERT_EQUAL_UINT8(1 - place, findNewest(flash.copies).nextPlace);

    flash = Flash();
    flash.put(LAST_COUNTER_BYTES, place);
    assertStored(NEWER_WITHOUT_PICTURE, flash);
    TEST_ASSERT_EQUAL_UINT8(1 - place, flash.save(OLDER));
    TEST_ASSERT_EQUAL_HEX32(0, flash.copies[1 - place].words[1]);
    assertStored(OLDER, flash);
  }
}

// The marker alone says how to read a copy, so one with a checksum that is
// right for another format must not count.
void test_the_marker_decides_how_a_copy_is_read() {
  // NEWER_BYTES with the marker of a copy without a Picture.
  static const uint8_t WRONG_MARKER[COPY_BYTES] = {
      0x72, 0x6F, 0x63, 0x53, 0x0D, 0x0C, 0x0B, 0x0A, 0x0B, 0x00, 0x00, 0x00,
      0x03, 0x00, 0x00, 0x00, 0x00, 0x20, 0x07, 0x15, 0x00, 0xFF, 0x12, 0x01,
      0x09, 0x00, 0x40, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x08,
      0x00, 0x03, 0x00, 0x00, 0x04, 0x05, 0x00, 0x06, 0x07, 0x00, 0x00, 0x08,
      0x30, 0x3D, 0xFB, 0x7E};
  // The other way round.
  static const uint8_t WRONG_MARKER_WITHOUT_PICTURE[WITHOUT_PICTURE_BYTES] = {
      0x74, 0x63, 0x69, 0x50, 0x0D, 0x0C, 0x0B, 0x0A, 0x0B, 0x00, 0x00, 0x00,
      0x03, 0x00, 0x00, 0x00, 0x00, 0x20, 0x07, 0x15, 0x00, 0xFF, 0x12, 0x01,
      0x09, 0x00, 0x40, 0x05, 0xCD, 0xA8, 0xDF, 0x8F};
  // An unknown marker, with the right checksum in the places of both formats.
  static const uint8_t UNKNOWN_MARKER[COPY_BYTES] = {
      0x6D, 0x6F, 0x6F, 0x5A, 0x0D, 0x0C, 0x0B, 0x0A, 0x0B, 0x00, 0x00, 0x00,
      0x03, 0x00, 0x00, 0x00, 0x00, 0x20, 0x07, 0x15, 0x00, 0xFF, 0x12, 0x01,
      0x09, 0x00, 0x40, 0x05, 0x7C, 0xB9, 0xEA, 0xB8, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x08,
      0x00, 0x03, 0x00, 0x00, 0x04, 0x05, 0x00, 0x06, 0x07, 0x00, 0x00, 0x08,
      0x8B, 0xD1, 0xD3, 0x5F};
  for (uint8_t place = 0; place < SETTINGS_COPIES; place++) {
    Flash flash;
    flash.put(WRONG_MARKER, place);
    assertStored(NOTHING_SAVED, flash);
    flash = Flash();
    flash.put(WRONG_MARKER_WITHOUT_PICTURE, place);
    assertStored(NOTHING_SAVED, flash);
    flash.put(UNKNOWN_MARKER, place);
    assertStored(NOTHING_SAVED, flash);
    TEST_ASSERT_EQUAL_UINT8(0, findNewest(flash.copies).nextPlace);

    // What comes after a copy without a Picture is not part of it.
    flash.put(NEWER_WITHOUT_PICTURE_BYTES, place);
    assertStored(NEWER_WITHOUT_PICTURE, flash);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_copy_has_exactly_the_expected_bytes);
  RUN_TEST(test_the_expected_bytes_are_read_in_either_place);
  RUN_TEST(test_a_copy_is_read_whatever_is_in_the_unused_bytes);
  RUN_TEST(test_every_mode_and_brightness_comes_back);
  RUN_TEST(test_every_best_score_of_every_mode_comes_back);
  RUN_TEST(test_every_color_of_every_key_comes_back);
  RUN_TEST(test_the_newer_copy_counts_and_the_older_one_is_replaced);
  RUN_TEST(test_a_blank_or_half_written_copy_does_not_count);
  RUN_TEST(test_a_copy_of_zeros_does_not_count);
  RUN_TEST(test_a_copy_with_any_flipped_bit_does_not_count);
  RUN_TEST(test_without_a_valid_copy_there_are_no_settings);
  RUN_TEST(test_what_earlier_firmware_saved_is_read);
  RUN_TEST(test_what_earlier_firmware_saved_does_not_count_with_a_flipped_bit);
  RUN_TEST(
      test_what_earlier_firmware_saved_stays_until_the_first_copy_is_complete);
  RUN_TEST(test_copies_without_a_picture_are_read_in_either_place);
  RUN_TEST(test_a_copy_without_a_picture_does_not_count_with_a_flipped_bit);
  RUN_TEST(test_copies_without_a_picture_stay_until_the_first_save_is_complete);
  RUN_TEST(test_the_newer_copy_counts_whether_or_not_it_has_a_picture);
  RUN_TEST(test_the_marker_decides_how_a_copy_is_read);
  return UNITY_END();
}
