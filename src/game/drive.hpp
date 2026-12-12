#pragma once
#include "game/collision.hpp"
#include "game/transmission.hpp"
namespace tm3 {
struct Driver {
    vec3 position{}, up{0, 1, 0};
    float yaw = 0, speed = 0, steering = 0, fall = 0;
    Transmission transmission;
    std::array<float, 4> spin{};
    size_t spawn = 0;
    vec3 forward() const;
    void reset(const Scene&, size_t slot);
    void step(const Scene&, Controls);
    static constexpr float dt = 1.f / 60;
};
} // namespace tm3
