#pragma once
#include "assets/scene.hpp"
#include <array>

namespace tm3 {
// Motion relative to the vehicle's translating and steering frame. The
// original contact numbers run from the wheels (0..3) to the roof (4..7).
struct ContactResponse {
    // Contacts run clockwise. CAR parts and suspension probes put left rear first.
    static constexpr int wheelPart[]{0, 1, 3, 2};
    struct Point {
        glm::ivec3 offset{}, velocity{}, springStep{}; // Q12, local console axes
    };
    std::array<Point, 8> points{};
    vec3 origin{};
    glm::mat3 basis{1};
    bool active = false;
    bool halfStep = false;

    // Return the common change in world velocity for driving and collision.
    vec3 applyQ12(const DriveSettings&, const glm::mat3& chassis, glm::ivec3 force);
    void advance(const CarModel&, const std::array<bool, 4>& supported = {});
    float wheelTravel(int part) const;
};
} // namespace tm3
