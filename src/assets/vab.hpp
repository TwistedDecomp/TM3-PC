#pragma once
#include "assets/disc.hpp"
#include <optional>

namespace tm3 {
// VAB indices are 8-bit. Reserve a disjoint range for resident CAR banks.
inline constexpr int carSoundBase = 256;
struct Sample {
    std::vector<int16_t> pcm;
    std::optional<size_t> loop;
    int pitch = 0x51c;
};
Sample decodeSample(const Bytes& bank, unsigned index);
} // namespace tm3
