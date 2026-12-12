#include "game/battle/specials.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/contact.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
namespace tm3 {
namespace {
constexpr vec3 up{0, 1, 0};
} // namespace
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
        ring.position.y += 20;
        ring.normal = d.up;
        auto axis = glm::normalize(glm::cross(d.up, glm::cross(d.forward(), d.up)));
        ring.step = flightStep(axis * glm::dot(axis, d.velocity)) * 2.f;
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
        auto heading = glm::normalize(glm::cross(d.up, glm::cross(d.forward(), d.up)));
        d.pendingImpulse += heading * (rear ? -4096.f : 4096.f);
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
    advanceContactAttacks(drivers, combat.specials);
    for (auto& d : drivers) {
        auto& p = d.parts;
        if (!p.drillVoice)
            continue;
        bool active = p.drillSpeed > 0 ||
                      std::any_of(combat.specials.begin(), combat.specials.end(), [&](auto& e) {
                          return e.kind == Effect::Drill && e.owner == int(d.model);
                      });
        int pitch = active && d.vitals.alive() ? 0x600 + ((p.drillSpeed * 3072 + 2048) >> 12) : 0;
        if (!pitch || !(p.frames & 1))
            combat.sounds.push_back({carSoundBase + int(d.model), pitch, d.position, p.drillVoice});
        if (!pitch)
            p.drillVoice = 0;
    }
    for (auto& effect : combat.specials) {
        Driver& owner = drivers[effect.owner];
        auto kind = effect.kind;
        if (!owner.vitals.alive() && kind != Effect::Blast && kind != Effect::Ring) {
            effect.age = effect.duration;
            continue;
        }
        if (kind != Effect::Blast && kind != Effect::Ring)
            effect.position = owner.position;
        if (!effect.age && (kind == Effect::Blast || kind == Effect::Ring))
            combat.sounds.push_back({26, 1200, effect.position});
        ++effect.age;
        bool consoleTick = (effect.age & 1) == 0;
        if (kind == Effect::Lunge || kind == Effect::Drill)
            continue;
        if ((kind == Effect::Blast || kind == Effect::Ring) && consoleTick) {
            effect.position += effect.step;
            effect.radius +=
                effect.age / 2 >= effect.duration / 8 ? std::max(16, effect.growth / 4) : effect.growth;
        }
        if (kind == Effect::Flame || kind == Effect::Wave) {
            if (consoleTick)
                emitSegment(combat, s, effect, owner);
            continue;
        }
        for (size_t i = 0; i < drivers.size(); ++i) {
            auto& d = drivers[i];
            if (!d.vitals.alive() ||
                (int(i) == effect.owner && (kind != Effect::Blast || !effect.affectsOwner)))
                continue;
            auto delta = d.position - effect.position;
            auto dist = std::max(glm::length(delta), 1.f);
            auto axis = delta / dist;
            if (consoleTick && !(effect.touched & (1u << i)) &&
                d.touches(s, effect.position, float(effect.radius))) {
                auto attenuate = [&](int value) {
                    return std::max(0, value - value * int(dist) / 2048);
                };
                d.vitals.damage(attenuate((effect.radial + effect.lift) / 4));
                contactImpulse(s.models[d.model], d,
                               axis * float(attenuate(effect.radial)) +
                                   up * float(attenuate(effect.lift)));
                effect.touched |= 1u << i;
            }
        }
    }
    std::erase_if(combat.specials, [](auto& effect) { return effect.age >= effect.duration; });
}
} // namespace tm3
