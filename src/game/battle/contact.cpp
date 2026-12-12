#include "game/battle/contact.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace tm3 {
int distance3D(vec3 delta) {
    // approximateDistance3D weights the three sorted components.
    std::array<int, 3> v{std::abs(int(delta.x)), std::abs(int(delta.y)), std::abs(int(delta.z))};
    std::sort(v.begin(), v.end());
    return v[2] + v[1] / 2 + v[0] / 4;
}
namespace {
constexpr float turn = 2 * std::numbers::pi_v<float> / 4096;
bool frontFace(const Scene& scene, const Driver& source, const Driver& other) {
    auto& bounds = scene.models[source.model].extent;
    auto right = glm::normalize(glm::cross(source.forward(), source.up));
    auto delta = other.position + other.up * (scene.models[other.model].extent.y * .5f) -
                 source.position - source.up * (bounds.y * .5f);
    float forward = glm::dot(delta, glm::cross(source.up, right));
    return forward > 0 && std::abs(glm::dot(delta, right)) * bounds.z <= bounds.x * forward &&
           std::abs(glm::dot(delta, source.up)) * bounds.z <= bounds.y * .5f * forward;
}
} // namespace
bool contactAttack(const Scene& s, Driver& attacker, Driver& other, std::span<SpecialEffect> effects) {
    for (auto& effect : effects) {
        if (effect.owner != int(attacker.model))
            continue;
        if (effect.kind == Effect::Drill) {
            if (effect.captured < 0 && frontFace(s, attacker, other))
                effect.captured = int(other.model);
            if (effect.captured == int(other.model))
                return true;
        }
        if (effect.kind == Effect::Lunge && !(effect.touched & (1u << other.model))) {
            auto axis = attacker.forward() * (effect.reverse ? -1.f : 1.f);
            // applyLungeHit tests actual travel, so a blocked lunge cannot
            // damage a car just because the engine is pushing forward.
            if (glm::dot(attacker.travel, axis) > 0 &&
                glm::dot(attacker.travel - other.travel, axis) > 0) {
                other.vitals.damage(600);
                effect.touched |= 1u << other.model;
            }
        }
    }
    return false;
}
void advanceContactAttacks(std::span<Driver> cars, std::span<SpecialEffect> effects) {
    for (auto& d : cars) {
        ++d.parts.frames;
        d.parts.held = false;
        if (d.parts.drillSpeed > 0 && d.parts.frames % 2 == 0 &&
            std::none_of(effects.begin(), effects.end(), [&](const SpecialEffect& e) {
                return e.kind == Effect::Drill && e.owner == int(d.model);
            })) {
            d.parts.drillSpeed = std::max(0, d.parts.drillSpeed - 8);
            d.parts.drillAngle = (d.parts.drillAngle + d.parts.drillSpeed) & 4095;
        }
    }
    for (auto& e : effects) {
        if (e.kind != Effect::Drill)
            continue;
        auto& owner = cars[e.owner];
        if (!owner.vitals.alive())
            continue;
        bool tick = (e.age & 1) != 0;
        auto& part = owner.parts;
        if (tick)
            part.drillSpeed = 0x2aa;
        if (e.captured >= 0) {
            auto& target = cars[e.captured];
            if (!target.vitals.alive() || distance3D(target.position - owner.position) > 1024 ||
                (tick && target.vitals.damage(15)))
                e.captured = -1;
            else {
                auto& pose = target.parts;
                pose.held = true;
                if (tick) {
                    int phase = (part.drillAngle * 3 + 1) / 2;
                    part.drillSpeed += int(std::round(204 * std::sin(phase * turn))) - 204;
                    pose.axis = owner.forward();
                    pose.roll = std::remainder(pose.roll + part.drillSpeed * turn, 4096 * turn);
                }
            }
        }
        if (tick)
            part.drillAngle = (part.drillAngle + part.drillSpeed) & 4095;
    }
    for (auto& d : cars)
        if (!d.parts.held)
            d.parts.roll -= std::clamp(d.parts.roll, -.13f, .13f);
}
} // namespace tm3
