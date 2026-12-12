#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include <algorithm>
#include <cstdint>

namespace tm3 {
namespace {
// Mode 2 of projectSegmentOntoFace reflects the unused travel, then adds
// 1.5 units of clearance. The next trace still starts at the tick origin.
glm::ivec3 reflectedEnd(glm::ivec3 start, glm::ivec3 end, const Hit& hit, glm::ivec3 normal) {
    auto remaining = (start - end) * (4096 - int(hit.fraction * 4096));
    int64_t dot = 0;
    for (int i = 0; i < 3; ++i)
        dot += int64_t(remaining[i]) * normal[i];
    auto scale = 2 * ((dot + 2048) >> 12) + 0x1800;
    for (int i = 0; i < 3; ++i) {
        int offset = int((scale * normal[i] + 2048) >> 12);
        end[i] += roundQ12(offset);
    }
    return end;
}
} // namespace

void Combat::advanceRicochet(Scene& s, Shot& shot, std::span<Driver> cars) {
    // The collision sphere and rendered model use the midpoint of one
    // complete 30 Hz segment, even when that segment crosses several faces.
    if (shot.age++ & 1)
        return;
    if (shot.pendingVehicle >= 0) {
        shot.position = shot.hitPosition;
        impact(s, shot, &cars[shot.pendingVehicle], {});
        shot.age = shot.duration;
        return;
    }
    auto start = consoleVector(shot.position);
    auto velocity = consoleVector(shot.velocity);
    auto end = start + scaleQ12(velocity, 136);
    int speed = std::min(int(shot.speed), std::max(1024, vectorLength(velocity)));
    glm::ivec3 normal{};
    int collisions = 0;
    while (true) {
        auto hit = traceMapSegment(s, worldVector(start), worldVector(end));
        if (!hit.found)
            break;
        normal = consoleVector(hit.normal * 4096.f);
        end = normal == glm::ivec3{} ? start : reflectedEnd(start, end, hit, normal);
        if (++collisions >= 4 || hit.material == 7) {
            shot.position = worldVector(end);
            impact(s, shot, nullptr, {});
            shot.age = shot.duration;
            return;
        }
    }
    if (collisions) {
        // updateRicochetProjectile derives the new direction from the
        // corrected endpoint and the last normal, then restores speed.
        auto incoming = normalizeQ12(start - end);
        int twice = 2 * dotQ12(normal, incoming);
        glm::ivec3 bounce;
        for (int i = 0; i < 3; ++i)
            bounce[i] = roundQ12(normal[i] * twice) - incoming[i];
        velocity = scaleQ12(normalizeQ12(bounce), int16_t(speed));
    }
    velocity.y += 512;
    shot.velocity = worldVector(velocity);
    shot.position = worldVector(end);
    shot.contactCenter = worldVector((start + end) / 2) + vec3(0, 64, 0);
    // The zero-speed case rotates backwards by 32 angle units.
    int spin = ((speed - 1024) / 1024) * 64 + 32;
    shot.frame.rotateX(spin);
    shot.frame.orthonormalize();

    if (outsideMap(s, shot.contactCenter)) {
        impact(s, shot, nullptr, {});
        shot.age = shot.duration;
        return;
    }

    // recordProjectileVehicleContact accepts the grid's sphere overlap
    // outright and records the vehicle transform as the impact location.
    for (size_t i = 0; i < cars.size(); ++i) {
        auto& car = cars[i];
        if (!car.vitals.alive() || (int(i) == shot.owner && shot.age / 2 + 1 < 16))
            continue;
        if (!car.touches(s, shot.contactCenter, 80))
            continue;
        shot.pendingVehicle = int(i);
        shot.hitPosition = worldVector(consoleVector(car.bodyOrigin()));
        return;
    }
}
} // namespace tm3
