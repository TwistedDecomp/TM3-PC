#include "game/battle/flight.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/projectiles.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace tm3 {
vec3 mountPosition(const CarModel& car, const Driver& driver, Mount mount) {
    auto right = glm::normalize(glm::cross(driver.forward(), driver.up));
    auto basis = glm::mat3(right, driver.up, glm::cross(right, driver.up));
    return driver.position + basis * car.mounts[size_t(mount)];
}

void contactImpulse(const CarModel& car, Driver& driver, vec3 impulse) {
    // vehicle_contact_setup.c and motion_step.c distribute the same Q12 impulse
    // to four wheel and four body contacts. Use their mean velocity change.
    auto& body = car.vehicle;
    float scale = (4096.f / body.wheelMass + 4096.f / body.bodyMass) * .5f;
    driver.velocity += impulse * (scale * (0x2222 / 262144.f));
}

vec3 flightStep(vec3 velocity) {
    // advanceBulletFlight uses a rounded Q12 displacement every console tick.
    // Split it evenly across two PC steps without adding a second rounding.
    return glm::floor(velocity * (136.f / 4096) + .5f) * .5f;
}

void levelRain(Shot& shot) {
    // updateSteeringProjectile corrects toward the missile's own horizontal axis.
    auto velocity = shot.velocity;
    auto flat = vec3(velocity.x, 0, velocity.z);
    if (glm::dot(flat, flat) < .001f)
        return;
    auto direction = glm::normalize(velocity) + glm::normalize(flat) * (0x300 / 4096.f);
    shot.velocity = glm::normalize(direction) * glm::length(velocity);
}

void Trail::sample(vec3 p, vec3 heading, int age) {
    if (!count)
        return;
    if (!(age % 2))
        index = (index + 1) % count;
    auto right = glm::cross(heading, vec3(0, 1, 0));
    right = glm::length(right) > .001f ? glm::normalize(right) : vec3(1, 0, 0);
    auto up = glm::cross(right, heading);
    auto base = p - heading * float(width);
    points[index] = {base - right * float(width), base + up * float(width), base + right * float(width)};
}

void Combat::steer(const Scene& s, Shot& shot, std::span<Driver> cars) {
    // The console advances the segment before calculating the next heading.
    if ((shot.age & 1) || shot.variant < 0)
        return;
    auto& def = projectile(shot.variant);
    auto& v = shot.velocity;
    auto& axis = shot.heading;
    auto pos = shot.position;
    int age = shot.age / 2 - 1;
    bool tracking = shot.target >= 0 && cars[shot.target].vitals.alive();
    vec3 delta{};
    if (tracking) {
        auto& target = cars[shot.target];
        delta = target.position + target.up * (s.models[target.model].extent.y * .5f) - pos;
        tracking = glm::length(delta) > 1.f;
    }
    if (shot.variant == 5) {
        v.y -= 512;
        return;
    }
    if (shot.variant == 7) {
        levelRain(shot);
        axis = glm::normalize(v);
    } else if (shot.variant == 4 || shot.variant == 8 || shot.variant == 17) {
        // updateLateralTrackingProjectile stores the old forward column in
        // velocity, then rotates the model toward the next correction.
        v = axis * shot.speed;
        auto right = glm::cross(axis, vec3(0, 1, 0));
        if (glm::length(right) > .001f)
            right = glm::normalize(right);
        float correction =
            tracking ? std::clamp(glm::dot(delta, right), -float(def.turn), float(def.turn)) : 0;
        axis = glm::normalize(axis + (right * correction - vec3(0, 222, 0)) / 4096.f);
        spawnParticle(s, pos, 128, 5, {0, 400, 0});
    } else if (tracking && def.turn) {
        auto desired = glm::normalize(delta);
        int spread = def.spread - age * 2;
        if (spread > 0) {
            spreadSeed = spreadSeed * 0x41c64e6du + 0x3039u;
            int angle = spread + int(spreadSeed >> 16 & 32767) % spread;
            float a = (angle & 1 ? -angle : angle) * (2 * std::numbers::pi_v<float> / 4096);
            desired = {desired.x * std::cos(a) - desired.z * std::sin(a), desired.y,
                       desired.z * std::cos(a) + desired.x * std::sin(a)};
        }
        float strength = def.fullTurn ? 1.f : std::max(0.f, glm::dot(axis, desired));
        axis = glm::normalize(axis + desired * (shot.turn * strength));
        v = axis * shot.speed;
    }
    if (shot.variant == 7 || shot.variant == 23)
        spawnParticle(s, pos, 128, 2, {v.x / 4, 256, v.z / 4});
    if (shot.variant == 16)
        spawnParticle(s, pos, 128, 5, {v.x / 4, 64, v.z / 4});
    shot.trail.sample(pos, axis, age);
}
} // namespace tm3
