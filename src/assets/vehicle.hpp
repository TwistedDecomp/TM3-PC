#pragma once
#include <array>
#include <cstdint>

namespace tm3 {
struct EngineSound {
    int sample{}, pitch{}, pitchScale{}, volume{}, volumeScale{};
};
struct DriveSettings {
    int32_t baseTorque{}, initialTorque{}, wheelScale{1};
    int turboScale{};
    std::array<int, 6> ratios{};
    std::array<float, 4> radii{22, 22, 22, 22};
    EngineSound sound;
};
} // namespace tm3
