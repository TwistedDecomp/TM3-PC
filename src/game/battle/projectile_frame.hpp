#pragma once
#include "game/battle/fixed.hpp"

namespace tm3 {
// Console rotation columns shared by lateral steering, models, trails and shadows.
struct ProjectileFrame {
    glm::ivec3 right{4096, 0, 0}, down{0, 4096, 0}, forward{0, 0, 4096};
    void face(glm::ivec3 direction);
    glm::ivec3 rotate(glm::ivec3 p) const { return (right * p.x + down * p.y + forward * p.z) >> 12; }
    glm::mat3 worldBasis() const {
        return glm::mat3(worldVector(right), -worldVector(down), -worldVector(forward)) / 4096.f;
    }
};
} // namespace tm3
