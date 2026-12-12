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
    auto hit = traceMapSegment(s, end - half * 2.f, end);
    shot.velocity.y -= 222;
    if (!hit.found) {
        shot.frame.face(normalizeQ12(consoleVector(shot.velocity)));
        return;
    }
    damageObject(s, hit.entry, 800, end);
    startFire(end);
    spawnParticle(s, end, 800, 0, {0, 700, 0});
    shot.age = shot.duration;
}

void Combat::startFire(vec3 point, int width) {
    auto& patch = fires.emplace_back(FirePatch{point, 0, 480, width, nextVoice++});
    sounds.push_back({10, 1400, point, patch.voice});
}

void Combat::ignite(Driver& d) {
    if (!d.burning) {
        if (!d.burnVoice)
            d.burnVoice = nextVoice++;
        sounds.push_back({10, 1400, d.position, d.burnVoice});
    } else if (d.model)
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
        if (++fire.age >= fire.duration && fire.voice)
            sounds.push_back({10, 0, fire.position, fire.voice});
    }
    std::erase_if(fires, [](auto& fire) { return fire.age >= fire.duration; });
    for (auto& d : drivers) {
        bool active = d.vitals.alive() && d.burning;
        if (d.burnVoice) {
            sounds.push_back({10, active ? 1400 : 0, d.position, d.burnVoice});
            if (!active)
                d.burnVoice = 0;
        }
        if (active && !(tick & 1))
            scatterParticle(s, d.bodyOrigin() + d.bodyBasis()[1] * 64.f, 120);
    }
}
} // namespace tm3
