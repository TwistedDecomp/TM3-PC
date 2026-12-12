#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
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
    float closest = 2;
    for (size_t i = 0; i < cars.size(); ++i) {
        auto& car = cars[i];
        if (int(i) == shot.owner || !car.vitals.alive() || !car.touches(s, shot.contactCenter, 0))
            continue;
        float time = vehicleIntercept(s, car, start, motion);
        if (time < closest) {
            closest = time;
            shot.pendingVehicle = int(i);
        }
    }
}

void advanceRing(Combat& combat, const Scene& s, std::span<Driver> cars, SpecialEffect& ring) {
    if (!ring.age)
        combat.sounds.push_back({26, 1200, ring.position});
    // updateMovingAreaEffect removes the ring on the tick after duration.
    if ((++ring.age & 1) || ring.age > ring.duration)
        return;
    ring.position += ring.step;
    int lateGrowth = std::max(16, ring.growth / 4);
    ring.radius += ring.age / 2 >= ring.duration / 8 ? lateGrowth : ring.growth;

    for (size_t i = 0; i < cars.size(); ++i) {
        auto& car = cars[i];
        if (!car.vitals.alive() || (int(i) == ring.owner && !ring.affectsOwner) ||
            (ring.touched & (1u << i)) || !car.touches(s, ring.position, ring.radius))
            continue;
        ring.touched |= 1u << i;
        auto delta = consoleVector(car.pivot(s)) - consoleVector(ring.position);
        int distance = vectorLength(delta);
        // applyRingContactDamage attenuates all three values independently.
        // Beyond 2048 the signed result reverses and health caps at maximum.
        auto attenuate = [distance](int value) { return value - value * distance / 2048; };
        auto push = normalizeQ12(delta) * attenuate(ring.radial);
        push.y -= 4096 * attenuate(ring.lift);
        contactImpulse(s.models[car.model], car, worldVector(push) / 4096.f);
        int damage = attenuate((ring.radial + ring.lift) / 4);
        if (damage < 0)
            car.vitals.health = std::min(car.vitals.maximum, car.vitals.health - damage);
        else
            car.vitals.damage(damage);
    }
}
} // namespace tm3
