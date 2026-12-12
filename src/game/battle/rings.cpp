#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>

namespace tm3 {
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
