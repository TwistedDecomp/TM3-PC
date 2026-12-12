#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
namespace tm3 {
void Combat::updateDrop(Scene& s, Shot& shot) {
    // updateMovingEffect traces a complete step. Scenery, fire and the
    // rising burst use the endpoint, even when the face lies partway along.
    auto half = bulletStep(shot.velocity);
    shot.position += half;
    if (++shot.age & 1)
        return;
    auto end = shot.position;
    auto hit = trace(s, end - half * 2.f, end);
    shot.velocity.y -= 222;
    if (!hit.found) {
        shot.frame.face(normalizeQ12(consoleVector(shot.velocity)));
        return;
    }
    damageObject(s, hit.entry, 800, end);
    fires.push_back({end});
    spawnParticle(s, end, 800, 0, {0, 700, 0});
    sounds.push_back({10, 1400, end});
    sounds.push_back({0, 1000, end});
    shot.age = shot.duration;
}

void Combat::ignite(Driver& d) {
    if (!d.burning)
        sounds.push_back({10, 1400, d.position});
    else if (d.model)
        // refreshVehicleEffect reschedules the CPU's short turbo response.
        d.turboDelay = 4 + randomEffect() % 15;
    d.burning = 240;
}
void Combat::updateFire(const Scene& s, std::span<Driver> drivers) {
    for (auto& fire : fires) {
        if (!(fire.age % 4))
            scatterParticle(s, fire.position, fire.width);
        for (auto& d : drivers) {
            if (!d.vitals.alive() || d.transmission.boosting ||
                !d.touches(s, fire.position, fire.width * .5f))
                continue;
            ignite(d);
        }
        ++fire.age;
    }
    std::erase_if(fires, [](auto& fire) { return fire.age >= fire.duration; });
    for (auto& d : drivers)
        if (d.vitals.alive() && d.burning && !(tick & 1))
            scatterParticle(s, d.position + d.up * 64.f, 120);
}
} // namespace tm3
