// The Simulator's hardware layer, as far as it is not the page: lets JavaScript
// pass Key events and the time to the Toy, and read what it shows.

#include <emscripten/bind.h>

#include <memory>
#include <optional>
#include <string>

#include <ModeList.h>
#include <Settings.h>
#include <Toy.h>

using namespace emscripten;

// A toy that is switched on.
struct PoweredToy {
  ModeList modeList;
  Toy toy;

  explicit PoweredToy(uint32_t seed)
      : toy(modeList.modes(), ModeList::COUNT, seed) {}
};

static std::unique_ptr<PoweredToy> powered;

// Like switching the toy off and on. Comes before everything about the Toy.
static void start(uint32_t seed, const Settings &saved, uint32_t now) {
  powered = std::make_unique<PoweredToy>(seed);
  powered->toy.start(now, saved);
}

static void keyPressed(uint8_t key, uint32_t now) {
  powered->toy.keyPressed(key, now);
}

static void keyReleased(uint8_t key, uint32_t now) {
  powered->toy.keyReleased(key, now);
}

static void update(uint32_t now) { powered->toy.update(now); }

// Red, green and blue of each Key in turn, at full Brightness. Only valid until
// the next start.
static val frame() {
  static_assert(sizeof(Frame) == 3 * KEY_COUNT, "The colors are not packed");
  return val(typed_memory_view(
      sizeof(Frame),
      reinterpret_cast<const uint8_t *>(powered->toy.frame().keys)));
}

static float brightness() { return powered->toy.brightness(); }

static uint8_t currentMode() { return powered->toy.currentMode(); }

// The Best Scores and the Picture are arrays in JavaScript.
template <size_t COUNT>
static val arrayOf(const uint8_t (&bytes)[COUNT]) {
  return val::array(bytes, bytes + COUNT);
}

// Missing ones are 0.
template <size_t COUNT>
static void setBytes(uint8_t (&bytes)[COUNT], const val &values) {
  const unsigned given = values["length"].as<unsigned>();
  for (unsigned i = 0; i < COUNT; i++) {
    bytes[i] = i < given ? values[i].as<uint8_t>() : 0;
  }
}

static val bestScoresOf(const Settings &settings) {
  return arrayOf(settings.bestScores);
}

static void setBestScores(Settings &settings, const val &scores) {
  setBytes(settings.bestScores, scores);
}

static val pictureOf(const Settings &settings) {
  return arrayOf(settings.picture.keys);
}

static void setPicture(Settings &settings, const val &colors) {
  setBytes(settings.picture.keys, colors);
}

// Undefined in JavaScript if there is nothing to save.
static std::optional<Settings> takeSaveRequest() {
  Settings toSave;
  if (!powered->toy.takeSaveRequest(toSave)) return std::nullopt;
  return toSave;
}

// How long a Key's contact has to settle before its next change counts at once,
// in milliseconds.
static uint32_t settlingMs() { return Toy::DEBOUNCE_MS; }

static uint8_t modeCount() { return ModeList::COUNT; }

// Of the Mode with this number, which must be from 1 to modeCount().
static std::string modeName(uint8_t number) { return ModeList::name(number); }

EMSCRIPTEN_BINDINGS(simulator) {
  value_object<Settings>("Settings")
      .field("mode", &Settings::mode)
      .field("brightness", &Settings::brightness)
      .field("bestScores", &bestScoresOf, &setBestScores)
      .field("picture", &pictureOf, &setPicture);
  register_optional<Settings>();
  function("start", &start);
  function("keyPressed", &keyPressed);
  function("keyReleased", &keyReleased);
  function("update", &update);
  function("frame", &frame);
  function("brightness", &brightness);
  function("currentMode", &currentMode);
  function("takeSaveRequest", &takeSaveRequest);
  function("settlingMs", &settlingMs);
  function("modeCount", &modeCount);
  function("modeName", &modeName);
}
