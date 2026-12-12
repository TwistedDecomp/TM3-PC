#include "game/battle/combat.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace tm3 {
void Combat::explode(const Scene& scene, const Driver& d) {
    const auto& car = scene.models[d.model];
    vec3 impact = d.fatalImpact.value_or(d.position);
    auto right = glm::normalize(glm::cross(d.forward(), d.up));
    glm::mat3 basis(right, d.up, glm::cross(right, d.up));
    // Keep the visual random stream independent of opponent decisions.
    auto roll = [&]() {
        debrisSeed = debrisSeed * 0x41c64e6du + 0x3039u;
        return int(debrisSeed >> 16 & 32767);
    };
    for (const auto& part : car.damagedParts) {
        if (!part.count || (part.kind >= 4 && (car.name == "SWEET" || car.name == "OUTLAW") &&
                            part.kind != d.parts.selection()))
            continue;
        vec3 position = d.position + basis * part.origin;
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
    float size = 2 * std::floor(glm::length(car.collisionBox().size()) * .5f);
    // explodeVehicle launches a stationary ring. It can hit any survivor.
    auto& ring = specials.emplace_back(
        SpecialEffect{Effect::Blast, int(d.model), impact, 60, 0, 0, -1, 128, 512, 512});
    ring.texture = 5;
    ring.color = vec3(128);
    ring.height = 80;
    ring.radiusScale = 0x555;
    bursts.push_back({impact, size});
    bursts.push_back({impact + vec3(0, size * .5f, 0), size, 0, 2});
    sounds.push_back({21, 1100, impact});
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
        auto hit = trace(scene, part.previous, part.position);
        if (!hit.found) {
            part.previous = part.position;
            return false;
        }
        vec3 contact = glm::mix(part.previous, part.position, hit.fraction);
        bursts.push_back({contact, 2 * part.radius});
        bursts.push_back({contact + vec3(0, part.radius, 0), 2 * part.radius, 0, 2});
        return true;
    });
}
} // namespace tm3
