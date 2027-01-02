#pragma once

#include <stdint.h>

// Any number of the 16 Keys, with one bit per Key.
typedef uint16_t KeySet;

// All 16 Keys.
static const KeySet WHOLE_GRID = 0xFFFF;

inline KeySet keyBit(uint8_t key) { return 1u << key; }

inline uint8_t countOf(KeySet keys) { return __builtin_popcount(keys); }

// The Key with the lowest number. There has to be one.
inline uint8_t firstOf(KeySet keys) { return __builtin_ctz(keys); }
