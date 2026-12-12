#include "game/battle/combat.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
namespace tm3 {
void Combat::spawnParticle(const Scene& s, vec3 p, int size, int sequence, vec3 velocity) {
    // initializeBurstParticle uses a 12 fps request (two ticks per sprite)
    // or 30 fps for scattered rising particles.
    int duration = (sequence == 5 ? 2 : 4) * int(s.effects[sequence].size());
    if (duration)
        particles.push_back({p, flightStep(velocity), size, sequence, duration});
}

void Combat::burstAndTriangles(const Scene& s, vec3 p) {
    spawnParticle(s, p, 1200, 0, {0, 700, 0});
    spawnParticle(s, p, 1200, 1, {});
    sounds.push_back({0, 1000, p});
    auto top = vec3(p.x, 16384, p.z);
    auto hit = trace(s, top, vec3(p.x, -16384, p.z));
    float floor = 16384 - 32768 * hit.fraction - 32;
    auto component = [&]() {
        int v = randomEffect();
        return (v & 1) ? v - 32768 : v;
    };
    for (int i = 0; i < 12; ++i) {
        int x = component(), y = randomEffect(), z = component();
        triangles.push_back({p, {2 * x, y, -2 * z}, floor, z % 16});
    }
}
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
    if (!hit.found)
        return;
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
    auto roll = [&]() {
        debrisSeed = debrisSeed * 0x41c64e6du + 0x3039u;
        return int(debrisSeed >> 16 & 32767);
    };
    auto sparks = [&](vec3 p, int width) {
        float rise = width * 4 - roll() % (width * 2);
        float offset = roll() % (width / 2) - width / 4;
        spawnParticle(s, p + vec3(offset, -offset / 4, -offset), width, 5, {0, rise, 0});
    };
    for (auto& fire : fires) {
        if (!(fire.age % 4))
            sparks(fire.position, fire.width);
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
            sparks(d.position + d.up * 64.f, 120);
}
} // namespace tm3
