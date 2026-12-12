#pragma once
#include "game/battle/fixed.hpp"
#include "game/drive.hpp"

namespace tm3 {
// Quantize the PC chassis once. Local and world points here use console axes.
struct VehicleFrame {
    glm::ivec3 origin, right, down, forward;
    explicit VehicleFrame(const Driver& d) {
        origin = consoleVector(d.position);
        auto side = glm::normalize(glm::cross(d.forward(), d.up));
        right = consoleVector(side * 4096.f);
        down = consoleVector(d.up * -4096.f);
        forward = consoleVector(glm::cross(d.up, side) * 4096.f);
    }
    glm::ivec3 world(glm::ivec3 p) const {
        return origin + ((right * p.x + down * p.y + forward * p.z) >> 12);
    }
    glm::ivec3 local(glm::ivec3 p) const {
        auto delta = p - origin;
        auto project = [&](glm::ivec3 axis) {
            return (axis.x * delta.x + axis.y * delta.y + axis.z * delta.z) >> 12;
        };
        return {project(right), project(down), project(forward)};
    }
};
} // namespace tm3
