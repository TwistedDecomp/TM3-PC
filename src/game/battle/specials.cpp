#include "game/battle/specials.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
namespace tm3 {
namespace {
constexpr vec3 up{0, 1, 0};
void ringHit(Driver& d, vec3 axis, float distance, float lift) {
    float strength = std::clamp(1 - distance / 2048, 0.f, 1.f);
    d.vitals.damage(int((2048 + lift) * .25f * strength));
    d.velocity += (axis * 2048.f + up * lift) * strength;
}
} // namespace
void beginSpecial(Combat& combat, const CarModel& car, Driver& d, int owner, bool rear) {
    auto start = [&](Effect kind, int ticks) {
        combat.specials.push_back({kind, owner, d.position, ticks * 2});
    };
    auto& name = car.name;
    if (name == "AUGER")
        start(Effect::Drill, 60);
    if (name == "AXEL")
        start(Effect::Ring, 15);
    if (name == "CLUBKID")
        start(Effect::Vortex, 181);
    if (name == "FIRE" || name == "DARKSIDE")
        start(Effect::Flame, 30);
    if (name == "HAMMER") {
        start(Effect::Lunge, 60);
        d.velocity += d.forward() * (rear ? -4096.f : 4096.f);
    }
    if (name == "OUTLAW")
        start(Effect::Arc, 90);
    if (name == "THUMPER")
        start(Effect::Wave, 15);
    int pitch = name == "AXEL"                         ? 0x3ac
                : name == "AUGER"                      ? 0x600
                : name == "FIRE" || name == "DARKSIDE" ? 0x514
                                                       : 0x4b0;
    combat.sounds.push_back({name == "CLUBKID" ? 4 : carSoundBase + owner, pitch, d.position});
}

void updateSpecials(Combat& combat, const Scene& s, std::span<Driver> drivers) {
    for (auto& effect : combat.specials) {
        Driver& owner = drivers[effect.owner];
        auto kind = effect.kind;
        if (!owner.vitals.alive() && kind != Effect::Vortex && kind != Effect::Blast &&
            kind != Effect::Ring) {
            effect.age = effect.duration;
            continue;
        }
        auto forward = owner.forward();
        if (kind != Effect::Vortex && kind != Effect::Blast)
            effect.position = owner.position;
        auto pos = effect.position + up * 65.f;
        ++effect.age;
        bool consoleTick = (effect.age & 1) == 0;
        if ((kind == Effect::Blast || kind == Effect::Ring) && consoleTick) {
            if (kind == Effect::Ring) {
                effect.growth = 200;
                effect.affectsOwner = false;
            }
            effect.radius +=
                effect.age / 2 >= effect.duration / 8 ? std::max(16, effect.growth / 4) : effect.growth;
        }
        if ((kind == Effect::Flame || kind == Effect::Wave) && consoleTick) {
            bool flame = kind == Effect::Flame;
            auto motion = forward * (flame ? 2300.f : 4096.f);
            if (flame)
                motion += glm::cross(forward, up) * (std::sin(effect.age * 3.5f) * 180.f);
            combat.shots.push_back({pos, motion, flame ? vec3(1, .4f, .05f) : vec3(.3f, .75f, 1),
                                    effect.owner, -1, Special, 0, 30, flame ? 4 : 16, 0,
                                    flame ? 0.f : 220.f, flame ? -3 : -4});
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
            auto facing = glm::dot(axis, forward);
            bool close = d.touches(s, pos + forward * s.models[owner.model].vehicle.halfLength, 100);
            switch (kind) {
            case Effect::Drill:
                if (effect.captured < 0 && close && facing > .5f)
                    effect.captured = i;
                if (effect.captured == int(i) && dist < 1024 && consoleTick) {
                    d.vitals.damage(15);
                    d.velocity = glm::mix(d.velocity, owner.velocity + up * 200.f, .3f);
                }
                break;
            case Effect::Lunge:
                if (!(effect.touched & (1u << i)) && dist < 450 &&
                    glm::dot(owner.velocity - d.velocity, axis) > 0) {
                    d.vitals.damage(600);
                    d.velocity += axis * 1500.f;
                    effect.touched |= 1u << i;
                }
                break;
            case Effect::Blast:
            case Effect::Ring:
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
                break;
            case Effect::Vortex:
                if (dist <= 2048 && consoleTick) {
                    float strength = 0x1f00 / dist + 256;
                    d.velocity += (-axis + glm::cross(axis, up) * .25f) * strength;
                    if (effect.age == effect.duration)
                        ringHit(d, axis, dist, 800);
                }
                break;
            case Effect::Arc:
                if (dist <= 2048 && !trace(s, pos, d.position + up * 60.f).found) {
                    effect.touched |= 1u << i;
                    if (consoleTick) {
                        d.vitals.damage(10);
                        d.velocity.y += 54;
                    }
                } else
                    effect.touched &= ~(1u << i);
                break;
            default:
                break;
            }
        }
    }
    std::erase_if(combat.specials, [](auto& effect) { return effect.age >= effect.duration; });
}
} // namespace tm3
