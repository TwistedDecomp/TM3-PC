#include "game/battle/specials.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/contact.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>
namespace tm3 {
void beginSpecial(Combat& combat, const CarModel& car, Driver& d, int owner, bool rear) {
    auto start = [&](Effect kind, int ticks) {
        combat.specials.push_back({kind, owner, d.position, ticks * 2});
    };
    auto& name = car.name;
    if (name == "AUGER")
        start(Effect::Drill, 60);
    if (name == "AXEL") {
        start(Effect::Ring, 15);
        auto& ring = combat.specials.back();
        VehicleFrame frame(d);
        ring.position = worldVector(frame.origin) + vec3(0, 20, 0);
        ring.frame = frame;
        auto axis = frame.forward;
        int speed = projectedSpeed(d, axis);
        ring.step = worldVector(scaleQ12(scaleQ12(axis, speed), 136));
        ring.growth = 200;
        ring.affectsOwner = false;
        ring.texture = 4;
        ring.height = 40;
        ring.radiusScale = 0;
        ring.color = vec3(128);
    }
    if (name == "FIRE" || name == "DARKSIDE")
        // updateFlameEmitter emits before testing oldAge > lifetime.
        start(Effect::Flame, 30 + 2);
    if (name == "HAMMER") {
        start(Effect::Lunge, 60);
        combat.specials.back().reverse = rear;
        auto heading = consoleVector(d.aimAxis(rear) * 4096.f);
        d.pendingImpulse += worldVector(heading);
    }
    if (name == "THUMPER")
        start(Effect::Wave, 15);
    int pitch = name == "AXEL"                         ? 0x3ac
                : name == "AUGER"                      ? 0x600
                : name == "RDKILL"                     ? 0x3e8
                : name == "FIRE" || name == "DARKSIDE" ? 0x514
                                                       : 0x4b0;
    if (name == "AUGER" && !d.parts.drillVoice)
        d.parts.drillVoice = combat.nextVoice++;
    combat.sounds.push_back({carSoundBase + owner, pitch, d.position, d.parts.drillVoice});
}

void updateSpecials(Combat& combat, const Scene& s, std::span<Driver> drivers) {
    advanceContactAttacks(s, drivers, combat.specials);
    for (auto& d : drivers) {
        auto& p = d.parts;
        if (!p.drillVoice)
            continue;
        bool drilling = std::any_of(combat.specials.begin(), combat.specials.end(), [&](auto& e) {
            return e.kind == Effect::Drill && e.owner == int(d.model);
        });
        if ((p.frames & 1) && d.vitals.alive())
            continue;
        int pitch =
            (drilling || p.drillSpeed) && d.vitals.alive() ? 0x600 + roundQ12(p.drillSpeed * 3072) : 0;
        combat.sounds.push_back({carSoundBase + int(d.model), pitch, d.pivot(s), p.drillVoice});
        if (!pitch)
            p.drillVoice = 0;
        else if (!drilling) {
            // updateVehicleDrill sets the pitch before subtracting eight.
            p.drillSpeed = std::max(0, p.drillSpeed - 8);
            p.drillAngle = (p.drillAngle + p.drillSpeed) & 4095;
        }
    }
    for (auto& effect : combat.specials) {
        if (effect.kind == Effect::Ring || effect.kind == Effect::Blast) {
            advanceRing(combat, s, drivers, effect);
            continue;
        }
        const auto& owner = drivers[effect.owner];
        if (!owner.vitals.alive()) {
            effect.age = effect.duration;
            continue;
        }
        effect.position = owner.position;
        ++effect.age;
        if (!(effect.age & 1) && (effect.kind == Effect::Flame || effect.kind == Effect::Wave))
            emitSegment(combat, s, effect, owner);
    }
    std::erase_if(combat.specials, [](const SpecialEffect& effect) {
        bool ring = effect.kind == Effect::Blast || effect.kind == Effect::Ring;
        return effect.age >= effect.duration + (ring ? 2 : 0);
    });
}
} // namespace tm3
