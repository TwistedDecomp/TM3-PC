#pragma once
#include "game/battle/fixed.hpp"
#include "game/drive.hpp"
#include "game/physics/contacts.hpp"

namespace tm3 {
// Quantize the PC chassis once. Local and world points here use console axes.
struct VehicleFrame : RotationQ12 {
    glm::ivec3 origin;
    explicit VehicleFrame(const Driver& d) {
        origin = consoleVector(d.bodyOrigin());
        auto basis = d.bodyBasis();
        right = consoleVector(basis[0] * 4096.f);
        down = consoleVector(basis[1] * -4096.f);
        forward = consoleVector(basis[2] * -4096.f);
    }
    glm::ivec3 world(glm::ivec3 p) const { return origin + (rotateQ12(p) >> 12); }
    glm::ivec3 local(glm::ivec3 p) const {
        auto delta = p - origin;
        auto project = [&](glm::ivec3 axis) {
            return (axis.x * delta.x + axis.y * delta.y + axis.z * delta.z) >> 12;
        };
        return {project(right), project(down), project(forward)};
    }
};

} // namespace tm3
