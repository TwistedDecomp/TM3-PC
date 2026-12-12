#include "game/battle/combat.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <limits>

namespace tm3 {
namespace {
// toggleRemoteBomb and the Eye marker share transformed corners 4 and 5.
vec3 rearContactCenter(const Driver& driver, const CarModel& car) {
    auto points = upperContacts(car, true);
    if (driver.response.active && !driver.drillPose) {
        auto at = [&](int i) {
            auto local = points[i] * 4096 + driver.response.points[4 + i].offset;
            return consoleVector(driver.position + driver.chassisBasis() * worldVector(local) / 4096.f);
        };
        return worldVector((at(0) + at(1)) / 2);
    }
    VehicleFrame frame(driver);
    return worldVector((frame.world(points[0]) + frame.world(points[1])) / 2);
}
} // namespace

void Combat::placeMarker(const Scene& scene, const Driver& driver, int owner, int slot) {
    auto p = rearContactCenter(driver, scene.models[driver.model]);
    p.y = groundHeight(scene, p);
    shots.push_back({p, {}, {}, owner, -1, slot, 0, std::numeric_limits<int>::max(), 0, 0, 0, -2});
    auto& shot = shots.back();
    shot.contactCenter = p;
    shot.voice = nextVoice++;
    sounds.push_back({20, 0x366, p, shot.voice, 0x3fff, SoundKind::Projectile});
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
            auto hit = traceMapSegment(scene, center, spoke[j]);
            // castGroundEffectRays uses the sample as a spoke index for debris.
            if (hit.entry >= 0)
                damageObject(scene, hit.entry, 500, ends[j][0]);
        }
    }
}
} // namespace tm3
