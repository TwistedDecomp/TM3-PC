#include "game/battle/flight.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/projectiles.hpp"
#include <algorithm>
#include <cmath>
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

vec3 flightStep(vec3 velocity) { return glm::floor(velocity * (136.f / 4096) + .5f) * .5f; }

vec3 bulletStep(vec3 velocity) {
    // advanceBulletFlight and updateMovingEffect use GPL12. Split the
    // integer displacement between PC frames only after the signed shift.
    return worldVector(scaleQ12(consoleVector(velocity), 136)) * .5f;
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
    if (shot.variant == 5) {
        v.y -= 512;
        return;
    }
    bool tracking = shot.target >= 0 && cars[shot.target].vitals.alive();
    glm::ivec3 delta{};
    if (tracking)
        delta = consoleVector(cars[shot.target].pivot(s)) - consoleVector(pos);
    auto forward = consoleVector(axis * 4096.f);
    if (shot.variant == 4 || shot.variant == 8 || shot.variant == 17) {
        // Lateral tracking moves along the previous matrix column. The
        // corrected column controls velocity on the following console tick.
        v = worldVector(scaleQ12(forward, int(shot.speed)));
        auto right = normalizeQ12({forward.z, 0, -forward.x});
        int offset = (delta.x * right.x + delta.z * right.z) >> 12;
        auto correction = scaleQ12(right, std::clamp(offset, -shot.turn, shot.turn));
        correction.y += 222;
        axis = worldVector(normalizeQ12(normalizeQ12(forward + correction))) / 4096.f;
        spawnParticle(s, pos, 128, 5, {0, 400, 0});
    } else if (shot.variant == 7 || (tracking && shot.turn)) {
        auto heading = normalizeQ12(consoleVector(v));
        glm::ivec3 correction;
        if (shot.variant == 7) {
            // Rain levels against its own horizontal axis, independent of lock.
            correction = scaleQ12(normalizeQ12({forward.x, 0, forward.z}), 0x300);
        } else {
            auto desired = normalizeQ12(delta);
            int spread = def.spread - age * 2;
            if (spread > 0) {
                spreadSeed = spreadSeed * 0x41c64e6du + 0x3039u;
                int angle = spread + int(spreadSeed >> 16 & 32767) % spread;
                auto cs = cosSinQ12(angle & 1 ? -angle : angle);
                desired = {roundQ12(desired.x * cs.x - desired.z * cs.y), desired.y,
                           roundQ12(desired.x * cs.y + desired.z * cs.x)};
            }
            int strength = def.fullTurn ? 4096 : std::max(0, dotQ12(heading, desired));
            correction = scaleQ12(desired, roundQ12(shot.turn * strength));
        }
        auto velocity = scaleQ12(normalizeQ12(heading + correction), int(shot.speed));
        v = worldVector(velocity);
        // updateEffectFacing normalizes velocity and then rebuilds the basis.
        axis = worldVector(normalizeQ12(normalizeQ12(velocity))) / 4096.f;
    }
    if (shot.variant == 7 || shot.variant == 23)
        spawnParticle(s, pos, 128, 2, {v.x / 4, 256, v.z / 4});
    if (shot.variant == 16)
        spawnParticle(s, pos, 128, 5, {v.x / 4, 64, v.z / 4});
    shot.trail.sample(pos, axis, age);
}
} // namespace tm3
