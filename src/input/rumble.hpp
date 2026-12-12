#pragma once
#include "assets/rumble.hpp"
#include <span>

namespace tm3 {
struct Motors {
    uint16_t low = 0, high = 0;
    bool operator==(const Motors&) const = default;
};

class Rumble {
    int smallRemaining = 0, largeRemaining = 0;
    int initial = 0, step = 0, age = 0;
    unsigned priority = 255;

  public:
    // Advance once per 60 Hz simulation step, including during the results screen.
    Motors update(const RumblePresets&, std::span<const uint8_t> requests);
};
} // namespace tm3
