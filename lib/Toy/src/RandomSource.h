#pragma once

#include <stdint.h>

// Repeatable random numbers: the same seed always gives the same sequence.
class RandomSource {
 public:
  explicit RandomSource(uint32_t seed) : state_(seed) {}

  // A number from 0 up to but not including `limit`, which must not be 0.
  uint32_t below(uint32_t limit) {
    return static_cast<uint32_t>((static_cast<uint64_t>(next()) * limit) >> 32);
  }

 private:
  // SplitMix32: small, and fine with any seed including 0.
  uint32_t next() {
    state_ += 0x9E3779B9u;
    uint32_t z = state_;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    return z ^ (z >> 16);
  }

  uint32_t state_;
};
