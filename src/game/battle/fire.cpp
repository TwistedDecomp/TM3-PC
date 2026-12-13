#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
namespace tm3 {
void ProjectileFrame::faceDrop(glm::ivec3 velocity) {
    // updateMovingEffect rebuilds the horizontal side even for an axial
    // drop. A vertical drop has no side vector, leaving only the head sprite.
    forward = normalizeQ12(velocity);
    right = {forward.z, 0, -forward.x};
    if (right == glm::ivec3{}) {
        forward = normalizeQ12(forward);
        down = {};
        return;
    }
    orthonormalize();
}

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
        shot.frame.faceDrop(consoleVector(shot.velocity));
        return;
    }
    damageObject(s, hit.entry, 800, end);
    startFire(end);
    spawnParticle(s, end, 800, 0, {0, 700, 0});
    shot.age = shot.duration;
}

void Combat::startFire(vec3 point, int width) {
    auto& patch = fires.emplace_back(FirePatch{point, 0, width, nextVoice++});
    sounds.push_back({10, 1400, point, patch.voice});
}

void Combat::ignite(Driver& d) {
    if (!d.vitals.alive() || d.transmission.boosting)
        return;
    if (!d.burnTicks) {
        d.burnAge = 0;
        d.burnVoice = nextVoice++;
    } else if (d.model)
        // refreshVehicleEffect reschedules the CPU's short turbo response.
        d.turboDelay = 4 + randomEffect() % 15;
    // updateSpriteEffect tests ticks >= 30 before incrementing. The
    // removal update still emits its particle at 4 * 30 + 1.
    d.burnTicks = 4 * 30 + 1;
}

// vehicle_wheel_update.c tests the speed of each grounded wheel, even
// when the car is not burning. Only eligible ticks advance its cooldown.
bool Driver::waterSplash() {
    bool wet = false;
    for (int wheel = 0; wheel < 4; ++wheel) {
        int part = ContactResponse::wheelPart[wheel];
        int surface = suspension.spriteSurface[part];
        if (surface < 0 || !suspension.supported[part])
            continue;
        auto motion = consoleVector(velocity * 4096.f);
        if (response.active)
            motion += consoleVector(chassisBasis() * worldVector(response.points[wheel].velocity));
        if (vectorLength((motion + 2048) >> 12) < 0x601)
            continue;
        auto& cooldown = suspension.spriteCooldown[part];
        if (cooldown) {
            --cooldown;
            continue;
        }
        cooldown = 5;
        wet |= surface == 3;
    }
    return wet;
}

void Combat::checkFireContacts(const Scene& s, std::span<Driver> drivers) {
    // The previous tick's grid is consumed before any vehicle moves.
    // A new sprite must finish its first update before it can spread.
    for (auto& source : drivers) {
        if (!source.vitals.alive() || !source.burnTicks || !source.burnAge)
            continue;
        auto center = source.pivot(s);
        for (auto& other : drivers)
            if (&other != &source && other.touches(s, center, 60))
                ignite(other);
    }
    for (auto& fire : fires)
        if (fire.age)
            for (auto& d : drivers)
                if (d.touches(s, fire.position, fire.width / 2))
                    ignite(d);
}

void Combat::updateFire(const Scene& s, std::span<Driver> drivers) {
    bool fullStep = !(tick & 1);
    if (fullStep) {
        for (auto& fire : fires) {
            if (!(fire.age & 1))
                scatterParticle(s, fire.position, fire.width);
            ++fire.age;
        }
        std::erase_if(fires, [&](const FirePatch& fire) {
            if (fire.age <= 8 * 30)
                return false;
            if (fire.voice)
                sounds.push_back({10, 0, fire.position, fire.voice});
            return true;
        });
    }
    for (auto& d : drivers) {
        bool splash = fullStep && d.vitals.alive() && d.waterSplash();
        if (!d.burnTicks)
            continue;
        auto center = d.pivot(s);
        if ((splash || d.transmission.boosting) && d.vitals.alive()) {
            d.burnTicks = 0;
            spawnParticle(s, d.bodyOrigin(), 200, 2);
        }
        // vehicle_frame.c applies damage once per tick. Refreshing the
        // sprite extends its lifetime without resetting damage or animation.
        if (fullStep && d.burnTicks && d.vitals.alive()) {
            d.vitals.damage(5);
            --d.burnTicks;
            ++d.burnAge;
            if (d.vitals.alive())
                scatterParticle(s, center, 120);
        }
        bool active = d.vitals.alive() && d.burnTicks;
        sounds.push_back({10, active ? 1400 : 0, center, d.burnVoice});
        if (!active) {
            d.burnTicks = 0;
            d.burnVoice = 0;
        }
    }
}
} // namespace tm3
