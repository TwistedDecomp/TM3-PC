#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include <cmath>
#include <limits>

namespace tm3 {
namespace {
// toggleRemoteBomb and the Eye marker share transformed corners 4 and 5.
vec3 rearContactCenter(const Driver& driver, const CarModel& car) {
    auto bounds = car.collisionBox();
    const auto& settings = car.vehicle;
    auto adjust = [](int extent, int adjustment) { return roundQ12(extent * (4096 + adjustment) / 2); };
    int y = roundQ12(-int(bounds.high.y) * settings.lowerBoundScale);
    int z = adjust(-int(bounds.high.z), settings.lengthAdjustment);
    auto right = glm::normalize(glm::cross(driver.forward(), driver.up));
    auto xAxis = consoleVector(right * 4096.f);
    auto yAxis = consoleVector(driver.up * -4096.f);
    auto zAxis = consoleVector(driver.aimAxis() * 4096.f);
    auto corner = [&](int x) {
        x = adjust(x, settings.widthAdjustment);
        return consoleVector(driver.position) + ((xAxis * x + yAxis * y + zAxis * z) >> 12);
    };
    return worldVector((corner(int(bounds.low.x)) + corner(int(bounds.high.x))) / 2);
}
} // namespace

void Combat::placeMarker(const Scene& scene, const Driver& driver, int owner, int slot) {
    auto p = rearContactCenter(driver, scene.models[driver.model]);
    // traceMapGroundHeight traces to an absolute Y and truncates in PSX coordinates.
    constexpr float bottom = -16384.f;
    auto hit = trace(scene, p, {p.x, bottom, p.z});
    p.y = hit.found ? std::ceil(p.y + (bottom - p.y) * hit.fraction) : bottom;
    shots.push_back({p, {}, {}, owner, -1, slot, 0, std::numeric_limits<int>::max(), 0, 0, 0, -2});
    sounds.push_back({20, 0x366, p});
}

void Combat::castGroundRays(Scene& scene, vec3 center) {
    std::array<std::array<vec3, 5>, 8> ends;
    for (int i = 0; i < 8; ++i) {
        auto heading = cosSinQ12(i * 0x200);
        for (int j = 0; j < 5; ++j) {
            auto elevation = cosSinQ12(0x400 - (j + 1) * 0x199);
            int horizontal = roundQ12(2048 * elevation.x);
            ends[i][j] = center + worldVector({roundQ12(horizontal * heading.x),
                                               -roundQ12(-horizontal * elevation.y),
                                               roundQ12(-horizontal * heading.y)});
        }
    }
    for (auto& spoke : ends) {
        for (int j = 0; j < 5; ++j) {
            auto hit = trace(scene, center, spoke[j]);
            // castGroundEffectRays uses the sample as a spoke index for debris.
            if (hit.entry >= 0)
                damageObject(scene, hit.entry, 500, ends[j][0]);
        }
    }
}
} // namespace tm3
