#pragma once
#include "assets/disc.hpp"
#include <optional>

namespace tm3 {
struct Sample {
    std::vector<int16_t> pcm;
    std::optional<size_t> loop;
};
Sample decodeSample(const Bytes& bank, unsigned index);
} // namespace tm3
