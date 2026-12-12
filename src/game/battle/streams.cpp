#include "game/battle/streams.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>

namespace tm3 {
int Combat::randomEffect() {
    effectSeed = effectSeed * 0x41c64e6du + 0x3039u;
    return int(effectSeed >> 16 & 32767);
}
constexpr int lifetime = 15;
void emitSegment(Combat& combat, const Scene& s, const SpecialEffect& emitter, const Driver& owner) {
    bool flame = emitter.kind == Effect::Flame;
    VehicleFrame transform(owner);
    auto mount = consoleVector(s.models[owner.model].mounts[size_t(Mount::Center)]);
    int frame;
    if (flame) {
        // initializeFlameEmitter samples the transform once before its first update.
        if (emitter.age == 2)
            combat.randomEffect();
        mount.z += (combat.randomEffect() & 15) - 8;
        frame = std::max(0, int(s.effects[0].size()) - 1);
    } else
        frame = emitter.age / 2 % std::max(1, int(s.effectSprites[2].size()));
    auto origin = worldVector(transform.world(mount));
    int speed = (flame ? 2400 : 4000) + projectedSpeed(owner, transform.forward);
    auto velocity = scaleQ12(transform.forward, speed);
    auto step = worldVector(scaleQ12(velocity, 136));
    auto axis = worldVector(transform.forward) / 4096.f;
    combat.streams.push_back({emitter.kind, emitter.owner, origin, step, axis, owner.bodyBasis()[1], frame});
}

void updateStreams(Combat& combat, Scene& scene, std::span<Driver> cars) {
    // The contact callbacks do not consume these effects. A segment can hit
    // several vehicles, including the same one again on a later console tick.
    std::erase_if(combat.streams, [&](StreamSegment& part) {
        bool flame = part.kind == Effect::Flame;
        int damage = flame ? 4 : 16;
        auto previous = part.position;
        part.position += part.step;
        auto hit = traceMapSegment(scene, previous, part.position);
        if (hit.found) {
            combat.damageObject(scene, hit.entry, damage, part.position);
            return true;
        }
        if (flame) {
            if (part.age > lifetime / 2 && (combat.randomEffect() & 63) == 1)
                combat.spawnParticle(scene, part.position + vec3(0, 80, 0), 128, 2);
            int interval = lifetime / std::max(1, int(scene.effects[0].size()));
            if (part.frame > 2 && (!interval || (part.age > 0 && part.age % interval == 0)))
                --part.frame;
        }
        if (part.age++ > lifetime)
            return true;
        int radius = std::max(flame ? 80 : 100, vectorLength(consoleVector(part.step)) / 2);
        for (auto& target : cars) {
            if (int(target.model) == part.owner || !target.vitals.alive() ||
                !target.touches(scene, part.midpoint(), radius))
                continue;
            if (flame)
                combat.ignite(target);
            else
                contactImpulse(scene.models[target.model], target, part.forward * float(8 * damage));
            // applyAnimatedEffectContact passes no source for flames.
            target.takeDamage(damage, flame ? -1 : part.owner);
        }
        return false;
    });
}
} // namespace tm3
