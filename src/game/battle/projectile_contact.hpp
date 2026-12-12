#pragma once
#include "game/drive.hpp"
#include <span>

namespace tm3 {
struct VehicleHit {
    int index = -1;
    glm::ivec3 point{};
};
VehicleHit traceVehicles(const Scene&, std::span<const Driver>, int owner, glm::ivec3 start,
                         glm::ivec3 end, int radius);
} // namespace tm3
