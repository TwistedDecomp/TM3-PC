#include "game/battle/streams.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/flight.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>

namespace tm3 {
int Combat::randomEffect() {
    effectSeed = effectSeed * 0x41c64e6du + 0x3039u;
    return int(effectSeed >> 16 & 32767);
}

namespace {
constexpr int lifetime = 15;
glm::ivec3 narrow(glm::ivec3 v) { return {int16_t(v.x), int16_t(v.y), int16_t(v.z)}; }

void sampleMount(Combat& combat, StreamSegment& part, const CarModel& car, const Driver& owner) {
    VehicleFrame transform(owner);
    auto mount = consoleVector(car.mounts[size_t(Mount::Center)]);
    if (part.flame())
        mount.z += (combat.randomEffect() & 15) - 8;
    part.basis = transform;
    part.position = narrow(transform.world(mount));
    int speed = (part.flame() ? 2400 : 4000) + projectedSpeed(owner, transform.forward);
    auto velocity = narrow(scaleQ12(transform.forward, speed));
    part.step = scaleQ12(velocity, 136);
}

bool emit(Combat& combat, const Scene& s, StreamEmitter& emitter, const Driver& owner) {
    auto& part = emitter.launch;
    if (owner.vitals.alive())
        sampleMount(combat, part, s.models[owner.model], owner);
    if (part.flame()) {
        // updateFlameEmitter still spawns from its saved transform when
        // the owner is gone. The lifetime test also follows the spawn.
        part.frame = std::max(0, int(s.effects[0].size()) - 1);
        combat.streams.push_back(part);
        int oldAge = emitter.count++;
        return owner.vitals.alive() && oldAge <= 30;
    }
    if (!owner.vitals.alive() || emitter.count >= 15)
        return false;
    ++emitter.count;
    part.frame = emitter.count % std::max(1, int(s.effectSprites[2].size()));
    combat.streams.push_back(part);
    return true;
}

void contacts(Combat& combat, const Scene& s, const StreamSegment& part, std::span<Driver> cars) {
    if (!part.registered(s))
        return;
    int radius = std::max(part.flame() ? 80 : 100, vectorLength(part.step) / 2);
    for (auto& target : cars) {
        if (int(target.model) == part.owner || !target.vitals.alive() ||
            !areaOverlap(s, part.center, radius, consoleVector(target.pivot(s)),
                         target.collisionRadius(s), std::nullopt))
            continue;
        if (part.flame()) {
            // applyAnimatedEffectContact passes no attacker for flame damage.
            combat.ignite(target);
            target.takeDamage(part.damage(), -1);
        } else {
            target.takeDamage(part.damage(), part.owner);
            contactImpulseQ12(s.models[target.model], target, part.basis.forward * (8 * part.damage()));
        }
    }
}

bool advance(Combat& combat, Scene& s, StreamSegment& part) {
    auto previous = part.position;
    part.position = narrow(previous + part.step);
    part.center = (previous + part.position) / 2;
    auto end = worldVector(part.position);
    auto hit = traceMapSegment(s, worldVector(previous), end);
    if (hit.found) {
        combat.damageObject(s, hit.entry, part.damage(), end);
        return false;
    }
    if (part.flame()) {
        if (part.age > lifetime / 2 && (combat.randomEffect() & 63) == 1)
            combat.spawnParticle(s, end + vec3(0, 80, 0), 128, 2);
        int interval = lifetime / std::max(1, int(s.effects[0].size()));
        if (part.frame > 2 && (!interval || (part.age > 0 && part.age % interval == 0)))
            --part.frame;
    }
    return part.age++ <= lifetime;
}
} // namespace

void startStream(Combat& combat, const CarModel& car, const Driver& owner, Effect kind) {
    auto& emitter = combat.emitters.emplace_back(StreamEmitter{{kind, int(owner.model)}});
    sampleMount(combat, emitter.launch, car, owner);
}

void updateStreams(Combat& combat, Scene& scene, std::span<Driver> cars) {
    // stepEntityListsAndCollisions consumes the previous grid first.
    // updateEntityList then walks the saved head, newest segment first.
    // A newly prepended segment cannot move or register until the next tick.
    for (const auto& part : combat.streams)
        contacts(combat, scene, part, cars);
    for (auto it = combat.streams.rbegin(); it != combat.streams.rend(); ++it)
        if (!advance(combat, scene, *it))
            it->age = -1;
    std::erase_if(combat.streams, [](const StreamSegment& part) { return part.age < 0; });
    std::erase_if(combat.emitters, [&](StreamEmitter& emitter) {
        return !emit(combat, scene, emitter, cars[emitter.launch.owner]);
    });
}
} // namespace tm3
