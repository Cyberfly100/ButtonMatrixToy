#pragma once

#include "RandomSource.h"

// Puts the items in a random order, all orders being equally likely.
template <typename Item>
void shuffle(Item *items, uint8_t count, RandomSource &random) {
  for (uint8_t left = count; left > 1; left--) {
    const uint8_t drawn = random.below(left);
    const Item last = items[left - 1];
    items[left - 1] = items[drawn];
    items[drawn] = last;
  }
}
