#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include "game/battle/projectile_contact.hpp"
#include <algorithm>

namespace tm3 {
// updateRingProjectile draws at the endpoint and detonates at the midpoint.
// A recorded vehicle hit resolves on the next tick, before one final step.
void Combat::advanceHead(const Scene& s, Shot& shot, std::span<Driver> cars) {
    auto half = bulletStep(shot.velocity);
    if (++shot.age & 1) {
        if (shot.pendingVehicle < 0)
            shot.position += half;
        return;
    }
    bool hit = shot.pendingVehicle >= 0;
    if (hit)
        impact(s, shot, &cars[shot.pendingVehicle], {});
    auto start = hit ? shot.position : shot.position - half;
    auto motion = half * 2.f;
    shot.position = start + motion;
    shot.contactCenter = worldVector((consoleVector(start) + consoleVector(shot.position)) / 2);
    auto v = shot.velocity;
    spawnParticle(s, shot.position, 128, 5, {int(v.x) / 4, 64, int(v.z) / 4});
    if (hit) {
        shot.age = shot.duration;
        return;
    }
    if (shot.age >= shot.duration || glm::any(glm::greaterThan(glm::abs(shot.position), vec3(32767)))) {
        impact(s, shot, nullptr, {});
        shot.age = shot.duration;
        return;
    }
    // The head retains its zero initial contact radius.
    auto contact =
        traceVehicles(s, cars, shot.owner, consoleVector(start), consoleVector(shot.position), 0);
    shot.pendingVehicle = contact.index;
    if (contact.index >= 0)
        cars[contact.index].vibrate(15);
}

void advanceRing(Combat& combat, const Scene& s, std::span<Driver> cars, SpecialEffect& ring) {
    if (!ring.age)
        combat.sounds.push_back({26, 1200, ring.position, 0, 256, SoundKind::Burst});
    // updateMovingAreaEffect removes the ring on the tick after duration.
    if ((++ring.age & 1) || ring.age > ring.duration)
        return;
    ring.position += ring.step;
    int lateGrowth = std::max(16, ring.growth / 4);
    ring.radius += ring.age / 2 >= ring.duration / 8 ? lateGrowth : ring.growth;

    auto center = consoleVector(ring.position);
    for (int j = 0; j < 3; ++j)
        center[j] = int16_t(center[j]); // entity header, independent of the drawing transform
    // updateEntityList walks the saved head. Axel replaces its corners
    // during every update, before the old ones can register in the grid.
    auto cornerY = ring.kind == Effect::Ring ? std::nullopt : std::optional(center.y);
    for (size_t i = 0; i < cars.size(); ++i) {
        auto& car = cars[i];
        if (!car.vitals.alive() || (int(i) == ring.owner && !ring.affectsOwner) ||
            (ring.touched & (1u << i)))
            continue;
        auto pivot = consoleVector(car.pivot(s));
        if (!areaOverlap(s, center, ring.radius, pivot, car.collisionRadius(s), cornerY))
            continue;
        ring.touched |= 1u << i;
        auto delta = pivot - center;
        int distance = vectorLength(delta);
        // applyRingContactDamage attenuates all three values independently.
        // Beyond 2048 the signed result reverses and health caps at maximum.
        auto attenuate = [distance](int value) { return value - value * distance / 2048; };
        auto push = normalizeQ12(delta) * attenuate(ring.radial);
        push.y -= 4096 * attenuate(ring.lift);
        contactImpulseQ12(s.models[car.model], car, push);
        int damage = attenuate((ring.radial + ring.lift) / 4);
        car.takeDamage(damage, ring.owner);
    }
}
} // namespace tm3
