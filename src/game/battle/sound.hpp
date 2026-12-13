#pragma once
#include <glm/glm.hpp>

namespace tm3 {
enum class SoundKind { Point, Projectile, Gun, Burst, Global, Engine };

struct SoundEvent {
    static constexpr int defaultPitch = -1;
    int sample, pitch;
    glm::vec3 position;
    // A positive ID addresses a continuing sound. A zero pitch releases it.
    unsigned voice = 0;
    int volume = 256;
    SoundKind kind = SoundKind::Point;
};
} // namespace tm3
