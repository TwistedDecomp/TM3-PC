#pragma once
#include "assets.hpp"
#include "input.hpp"

namespace tm3 {
struct Hit {
    float fraction = 1;
    vec3 normal{};
    bool found = false;
};
Hit trace(const Scene&, vec3 from, vec3 to);
struct Driver {
    vec3 position{}, up{0, 1, 0};
    float yaw = 0, speed = 0, spin = 0, steering = 0, fall = 0;
    size_t spawn = 0;
    vec3 forward() const;
    void reset(const Scene&, size_t slot);
    void step(const Scene&, Controls);
    static constexpr float dt = 1.f / 60;
};
} // namespace tm3
