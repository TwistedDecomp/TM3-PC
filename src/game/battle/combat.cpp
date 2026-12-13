#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/projectiles.hpp"
#include <algorithm>
#include <cmath>
namespace tm3 {
void Combat::beginFrame() {
    sounds.clear();
    ++tick;
    if (!(tick & 1)) {
        std::erase_if(triangles, [](TriangleParticle& p) {
            if (p.position.y < p.floor)
                return true;
            p.velocity.y -= 0x760;
            p.position += vec3((p.velocity + glm::ivec3(512)) >> 10);
            p.angle = (p.angle + p.spin) & 4095;
            return false;
        });
    }
    std::erase_if(particles, [](Particle& part) { return !part.advance(); });
    destroyed.clear();
    std::erase_if(fragments, [](Fragment& f) { return ++f.age >= 150; });
}
void Combat::beforeVehicles(Scene& s, std::span<Driver> drivers) {
    if (tick & 1) {
        checkFireContacts(s, drivers);
        updateStreams(*this, s, drivers);
    }
}

void Combat::fire(const Scene& s, std::span<Driver> drivers, size_t index, Controls input) {
    auto& d = drivers[index];
    auto& model = s.models[d.model];
    auto& inventory = d.inventory;
    bool press = input.secondary && (index || !d.triggerHeld);
    d.triggerHeld = input.secondary;
    if (!d.vitals.alive())
        return;
    bool cooling = inventory.cooldown() > 0 && !active(index, inventory.selected);
    if (cooling)
        --inventory.cooldown();
    // vehicle_frame.c retains the muzzle position for one console tick,
    // including a trigger release on the intervening PC frame.
    constexpr int gunInterval = 8;
    if (d.gunDelay != gunInterval)
        d.muzzleFlash.reset();
    if (d.gunDelay > 0)
        --d.gunDelay;
    if (d.frozen)
        return;
    if (!input.primary)
        d.gunDelay = 0;
    else if (!d.gunDelay) {
        auto heading = consoleVector(d.aimAxis() * 4096.f);
        auto side = d.rightSide ? Mount::Right : Mount::Left;
        auto p = mountPosition(model, d, side);
        d.muzzleFlash = p;
        int speed = 6144 + projectedSpeed(d, heading, side);
        auto velocity = worldVector(scaleQ12(heading, speed));
        shots.push_back({p, velocity, {1, 1, 0}, int(index), -1, -1, 0, 360, 10, 0, 0, -1});
        sounds.push_back({8, 0x6f4, p, unsigned(index + 1), 132, SoundKind::Gun});
        d.rightSide = !d.rightSide;
        d.gunDelay = gunInterval;
        d.vibrate(0);
    }
    if (press && std::any_of(specials.begin(), specials.end(), [&](const SpecialEffect& e) {
            return e.owner == int(index) && (e.kind == Effect::Drill || e.kind == Effect::Lunge);
        }))
        return;
    auto slot = inventory.selected;
    // CPU rear actions follow the special command path, bypassing the timer.
    if (!press || (!index && !inventory.ammo[slot]) || (cooling && !(index && input.lookBack)))
        return;
    // prepareWeaponAimTarget keeps the CPU pursuit target for both launch
    // directions. A fallback selection may only lock onto the player.
    int target = index ? input.target : -1;
    if (target < 0) {
        target = selectTarget(s, drivers, index, input.lookBack);
        if (index && target > 0)
            target = -1;
    }
    fireSelected(s, drivers, index, input.lookBack, target);
}

void Combat::freeze(const Scene& s, std::span<Driver> drivers, size_t index) {
    auto& d = drivers[index];
    launch(*this, s, d, Freeze, 3, selectTarget(s, drivers, index, false), false);
    applyPendingImpulse(s.models[d.model], d);
}

void Combat::fireSelected(const Scene& s, std::span<Driver> drivers, size_t index, bool rear,
                          int target) {
    auto& d = drivers[index];
    auto& inventory = d.inventory;
    auto& model = s.models[d.model];
    auto slot = inventory.selected;
    if (active(index, slot)) {
        if (slot == Special && model.name == "SWEET") {
            sounds.push_back({carSoundBase + int(d.model), 0x4b0, d.position});
            d.specialFeedback(model);
        }
        if (slot == Eye)
            for (auto& shot : shots)
                if (shot.owner == int(index) && shot.slot == Eye)
                    launchBeam(*this, s, index, &shot.position);
        inventory.cooldown() = 60;
        for (auto& shot : shots)
            if (shot.owner == int(index) && shot.slot == slot && shot.detonable()) {
                shot.position = shot.triggerPosition();
                if (shot.variant == 16)
                    impact(s, shot, shot.pendingVehicle < 0 ? nullptr : &drivers[shot.pendingVehicle],
                           {});
                shot.duration = shot.age;
            }
        return;
    }
    constexpr int variants[]{0, 1, 2, 3, 4, -1, 5, 6, 7, 8};
    if (slot <= Mortar && slot != Remote) {
        launch(*this, s, d, slot, variants[slot], target, rear);
    } else if (slot == Radar) {
        launchBeam(*this, s, index, nullptr);
    } else if (slot == Remote || slot == Eye) {
        placeMarker(s, d, int(index), slot);
    } else if (slot == Ship || slot == Lightning || (slot == Special && model.name == "OUTLAW")) {
        startArc(*this, s, d, slot);
    } else if (slot == Special && model.name == "CLUBKID") {
        startVortex(*this, s, d);
    } else if (slot == Special) {
        beginSpecial(*this, model, d, index, rear);
        launchSpecial(*this, s, d, target, rear);
    } else
        return;
    applyPendingImpulse(model, d);
    if (slot == Special && !index)
        d.specialFeedback(model);
    inventory.cooldown() = slot == Speed ? 12 : slot == Special && model.name == "OUTLAW" ? 240 : 60;
    if (!index && !active(index, slot) && --inventory.ammo[slot] == 0)
        inventory.cycle(1);
}

void Combat::damageObject(Scene& scene, int entry, int damage, vec3 point) {
    if (entry < 0)
        return;
    auto& obj = scene.objects.at(entry);
    if (obj.destroyed())
        return;
    auto& frame = obj.current();
    obj.damage += damage;
    if (obj.damage < frame.threshold)
        return;
    // applyMapEntryDamage advances one frame per hit and carries the total.
    ++obj.state;
    if (obj.destroyed())
        destroyed.push_back(entry);
    spawnParticle(scene, point, 500, 0);
    if (!frame.fragments)
        return;
    for (size_t i = frame.range.first; i < frame.range.first + frame.range.count; i += 3) {
        auto& mesh = scene.terrain;
        vec3 middle = (mesh[i].position + mesh[i + 1].position + mesh[i + 2].position) / 3.f;
        vec3 outward = middle - point;
        outward.y = std::abs(outward.y) + 150;
        fragments.push_back({{i, 3}, middle, glm::normalize(outward) * (500.f + float(i % 600))});
    }
}

void Combat::update(Scene& s, std::span<Driver> drivers) {
    // updateAnimatedLateralProjectile emits after tickCountdown too,
    // including its final tick. Process only tails from earlier frames.
    std::erase_if(fading, [&](Shot& shot) {
        if (!(++shot.age & 1)) {
            shot.trail.sample(shot.position, shot.frame);
            if (shot.lateral())
                scatterParticle(s, shot.position, int(s.effectSizes[0].x));
        }
        return shot.age >= shot.duration;
    });
    updateFire(s, drivers);
    updateSpecials(*this, s, drivers);
    advanceArcs(*this, s, drivers);
    advanceBeams(*this, s, drivers);
    updateVortices(*this, s, drivers);
    for (auto& shot : shots) {
        auto& p = shot.position;
        if (shot.age >= shot.duration)
            continue;
        if (shot.variant == -5) {
            updateDrop(s, shot);
            continue;
        }
        if (shot.slot == Remote || shot.slot == Eye) {
            if (!drivers[shot.owner].vitals.alive())
                shot.age = shot.duration;
            else {
                ++shot.age;
                if (shot.slot == Eye)
                    continue;
                for (auto& other : drivers)
                    if (int(other.model) != shot.owner && other.vitals.alive() &&
                        other.touches(s, p, 28))
                        shot.age = shot.duration;
            }
            continue;
        }
        if (shot.variant == 16) {
            advanceHead(s, shot, drivers);
            continue;
        }
        if (shot.slot == Ricochet) {
            advanceRicochet(s, shot, drivers);
            continue;
        }
        bool fullStep = shot.age & 1;
        advanceProjectile(s, shot, drivers);
        // updateAnimatedLateralProjectile also scatters a spark on impact.
        if (fullStep && shot.lateral())
            scatterParticle(s, shot.position, int(s.effectSizes[0].x));
    }
    detonate(s, drivers);
}
} // namespace tm3
