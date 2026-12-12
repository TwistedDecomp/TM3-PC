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
    glm::ivec3 rotateQ12(glm::ivec3 p) const { return right * p.x + down * p.y + forward * p.z; }
    glm::ivec3 world(glm::ivec3 p) const { return origin + (rotateQ12(p) >> 12); }
    glm::ivec3 local(glm::ivec3 p) const {
        auto delta = p - origin;
        auto project = [&](glm::ivec3 axis) {
            return (axis.x * delta.x + axis.y * delta.y + axis.z * delta.z) >> 12;
        };
        return {project(right), project(down), project(forward)};
    }
};

// setupVehicleContacts adjusts each bound before rotating the corners.
// Contacts 7 and 6 face forward. Remote and Eye use 4 and 5 at the rear.
inline std::array<glm::ivec3, 2> upperContacts(const CarModel& car, bool rear) {
    auto bounds = car.collisionBox();
    const auto& settings = car.vehicle;
    auto adjust = [](int extent, int adjustment) { return roundQ12(extent * (4096 + adjustment) / 2); };
    int y = roundQ12(-int(bounds.high.y) * settings.lowerBoundScale);
    int z = adjust(-int(rear ? bounds.high.z : bounds.low.z), settings.lengthAdjustment);
    return {{{adjust(int(bounds.low.x), settings.widthAdjustment), y, z},
             {adjust(int(bounds.high.x), settings.widthAdjustment), y, z}}};
}
} // namespace tm3
