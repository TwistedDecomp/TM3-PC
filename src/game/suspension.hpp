#pragma once
#include "game/collision.hpp"

namespace tm3 {
struct Suspension {
    // Order follows CAR part numbers (front left/right, rear left/right).
    std::array<float, 4> offset{};
    vec3 normal{0, 1, 0};
    int grounded = 0;
    std::array<bool, 4> supported{};
    std::array<int, 4> spriteMaterial{-1, -1, -1, -1};
    std::array<int, 4> spriteCooldown{};
    float grip = 0, slidingGrip = 0, drag = 0;
    bool fatal = false;

    void solve(const Scene&, const DriveSettings&, vec3 heading, vec3& position, vec3& velocity,
               vec3& up, float dt);
};
} // namespace tm3
