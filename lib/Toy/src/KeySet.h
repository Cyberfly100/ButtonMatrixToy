#pragma once

#include <stdint.h>

// Any number of the 16 Keys, with one bit per Key.
typedef uint16_t KeySet;

// All 16 Keys.
static const KeySet WHOLE_GRID = 0xFFFF;

// Held together, they open the Menu or cancel it.
static const KeySet ALL_CORNERS = 1 << 0 | 1 << 3 | 1 << 12 | 1 << 15;

inline KeySet keyBit(uint8_t key) { return 1u << key; }

inline bool isCorner(uint8_t key) { return keyBit(key) & ALL_CORNERS; }

inline uint8_t countOf(KeySet keys) { return __builtin_popcount(keys); }

// The Key with the lowest number. There has to be one.
inline uint8_t firstOf(KeySet keys) { return __builtin_ctz(keys); }
