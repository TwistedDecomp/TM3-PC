#pragma once
#include "game/drive.hpp"
#include <span>

namespace tm3 {
struct Combat;
struct Vortex {
    vec3 position;
    int owner;
    unsigned voice;
    int cornerY;
    int age = 0, angularSpeed = 0xa000, angle = 0;
    float yaw = 0, scale = .125f;
    vec3 color{};
};
void startVortex(Combat&, const Scene&, const Driver&);
void updateVortices(Combat&, const Scene&, std::span<Driver>);
} // namespace tm3
