#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace tm3 {
void Combat::explode(const Scene& scene, const Driver& d) {
    const auto& car = scene.models[d.model];
    vec3 impact = d.fatalImpact.value_or(worldVector(consoleVector(d.bodyOrigin())));
    auto basis = d.bodyBasis();
    // Keep the visual random stream independent of opponent decisions.
    auto roll = [&]() {
        debrisSeed = debrisSeed * 0x41c64e6du + 0x3039u;
        return int(debrisSeed >> 16 & 32767);
    };
    for (const auto& part : car.damagedParts) {
        if (!part.count || (part.kind >= 4 && (car.name == "SWEET" || car.name == "OUTLAW") &&
                            part.kind != d.parts.selection()))
            continue;
        vec3 position = d.bodyOrigin() + basis * part.origin;
        vec3 direction = position - impact;
        direction.y = 4 * std::abs(direction.y);
        if (glm::length(direction) < .01f)
            direction = d.up;
        vec3 velocity = glm::normalize(direction);
        for (int k = 0; k < 3; k++)
            velocity[k] *= 512 + roll() % 1024;
        vec3 axis{roll() % 128 - 64, roll() % 128 - 64, roll() % 128 - 64};
        axis = glm::length(axis) > 0 ? glm::normalize(axis) : d.up;
        float spin = (roll() % 409) * (30 * 2 * std::numbers::pi_v<float> / 4096);
        vec3 offset = part.pivot - part.origin;
        float radius = 1;
        for (size_t i = part.first; i < part.first + part.count; ++i)
            radius = std::max(radius, glm::length(car.car[i].position + offset));
        debris.push_back({d.model,
                          {part.first, part.count},
                          basis,
                          offset,
                          position,
                          position,
                          velocity + d.velocity,
                          axis,
                          spin,
                          radius,
                          2 * (1 + roll() % 4)});
    }
    // explodeVehicle supplies no attacker for the wreck ring.
    auto& ring =
        specials.emplace_back(SpecialEffect{Effect::Blast, -1, impact, 60, 0, 0, -1, 128, 512, 512});
    ring.texture = 5;
    ring.color = vec3(128);
    ring.height = 80;
    ring.radiusScale = 0x555;
    wreckBurst(scene, impact, d.collisionRadius(scene));
    sounds.push_back({21, 1100, impact, 0, 256, SoundKind::Global});
}

void Combat::advanceDebris(const Scene& scene) {
    std::erase_if(debris, [&](Debris& part) {
        part.velocity.y -= 1888 * Driver::dt;
        part.position += part.velocity * Driver::dt;
        if (++part.age >= 300)
            return true; // No ground below an out-of-bounds wreck.
        if (--part.traceDelay)
            return false;
        // model_debris.c checks a swept path once per four console frames.
        part.traceDelay = 8;
        auto hit = traceMapSegment(scene, part.previous, part.position);
        if (!hit.found) {
            part.previous = part.position;
            return false;
        }
        auto contact = mapContact(consoleVector(part.previous), consoleVector(part.position), hit);
        wreckBurst(scene, worldVector(contact), int(part.radius));
        return true;
    });
}
} // namespace tm3
