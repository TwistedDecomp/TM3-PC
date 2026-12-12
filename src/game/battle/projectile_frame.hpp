#pragma once
#include "game/battle/fixed.hpp"

namespace tm3 {
// Console rotation columns shared by lateral steering, models, trails and shadows.
struct ProjectileFrame : RotationQ12 {
    void face(glm::ivec3 direction);
    void faceDrop(glm::ivec3 velocity);
};
} // namespace tm3
