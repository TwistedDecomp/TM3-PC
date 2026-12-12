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
    int bodyMass = 128, wheelMass = 256;
    int playerHealth = 4096, computerHealth = 4096;
    int impactDealt = 2048, impactReceived = 2048;
    int throttle = 15, reverseThrottle = 11, pathSpeed = 6000, prediction = 20, targetRadius = 8192;
    int actionInterval = 10, alternateActionInterval = 40, pathInterval = 45;
    std::array<int, 12> weights{};
    struct Proximity {
        int distance, radius;
    };
    std::array<Proximity, 3> proximity{};
    std::array<int, 4> targetAngles{228, 456, 3868, 3640};
    std::array<int, 3> targetDistances{500, 4000, 6000};
    std::array<std::array<uint8_t, 16>, 12> actions{};
    int nearDistance = 1000, farDistance = 3000, damageTargetThreshold = 1800;
    int lowerBoundScale = 4096, widthAdjustment = 4096, lengthAdjustment = 4096;
    float halfTrack = 48, halfLength = 84;
};
} // namespace tm3
