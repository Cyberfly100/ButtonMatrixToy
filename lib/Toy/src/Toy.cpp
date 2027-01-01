#include "Toy.h"

Toy::Toy(Mode *const *modes, uint8_t modeCount, uint32_t seed)
    : modes_(modes), modeCount_(modeCount), random_(seed) {}

void Toy::start(uint32_t now) { startCurrentMode(now); }

void Toy::keyPressed(uint8_t key, uint32_t now) {
  if (key >= KEY_COUNT) return;
  ModeContext context = {now, frame_, random_};
  modes_[current_]->keyPressed(key, context);
}

void Toy::keyReleased(uint8_t, uint32_t) {}

void Toy::update(uint32_t now) {
  ModeContext context = {now, frame_, random_};
  modes_[current_]->update(context);
}

void Toy::startCurrentMode(uint32_t now) {
  frame_.clear();
  ModeContext context = {now, frame_, random_};
  modes_[current_]->start(context);
}
