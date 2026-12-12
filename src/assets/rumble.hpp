#pragma once
#include <array>
#include <cstdint>

namespace tm3 {
struct RumblePreset {
    uint8_t hold, duration, initial, target;
    uint32_t priority;
};
using RumblePresets = std::array<RumblePreset, 38>;
} // namespace tm3
