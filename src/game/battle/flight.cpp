#include "game/battle/flight.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/projectiles.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>
#include <cmath>
namespace tm3 {
int projectedSpeed(const Driver& d, glm::ivec3 axis, Mount contact) {
    // vehicle_frame.c takes one gun contact. Other projectiles average
    // contacts 7 and 6 first, then round dotVec32By16 and the Q12 speed.
    auto base = consoleVector(d.velocity * 4096.f);
    auto left = base + d.frontMotion[0];
    auto right = base + d.frontMotion[1];
    auto v = contact == Mount::Left ? left : contact == Mount::Right ? right : (left + right) / 2;
    int64_t sum = 0;
    for (int i = 0; i < 3; ++i)
        sum += int64_t(v[i]) * axis[i];
    return roundQ12(int((sum + 2048) >> 12));
}

vec3 mountPosition(const CarModel& car, const Driver& driver, Mount mount) {
    auto p = consoleVector(car.mounts[size_t(mount)]);
    return worldVector(VehicleFrame(driver).world(p));
}

static void applyImpulse(const CarModel& car, Driver& driver, vec3 impulse) {
    if (impulse == vec3{})
        return;
    // vehicle_contact_setup.c rounds the reciprocal mass scale first.
    // advanceContactPoint then rounds each signed component in console axes.
    auto force = consoleVector(impulse * 4096.f);
    auto response = [&](int mass) {
        auto rounded = [](int64_t product) { return int((product + 0x20000) >> 18); };
        int scale = rounded(int64_t(0x40000000 / mass) * 0x2222);
        glm::ivec3 delta{};
        for (int i = 0; i < 3; ++i)
            delta[i] = rounded(int64_t(force[i]) * scale);
        return delta;
    };
    // The PC chassis shares the mean of four wheel and four body velocities.
    auto sum = response(car.vehicle.wheelMass) + response(car.vehicle.bodyMass);
    driver.velocity += worldVector(sum) / 8192.f;
}

void contactImpulse(const CarModel& car, Driver& driver, vec3 impulse) {
    driver.impulseFeedback(impulse);
    applyImpulse(car, driver, impulse);
}

void applyPendingImpulse(const CarModel& car, Driver& driver) {
    // Each launch has already requested feedback for its own recoil.
    applyImpulse(car, driver, driver.pendingImpulse);
    driver.pendingImpulse = {};
}

vec3 flightStep(vec3 velocity) { return glm::floor(velocity * (136.f / 4096) + .5f) * .5f; }

vec3 bulletStep(vec3 velocity) {
    // advanceBulletFlight and updateMovingEffect use GPL12. Split the
    // integer displacement between PC frames only after the signed shift.
    return worldVector(scaleQ12(consoleVector(velocity), 136)) * .5f;
}

void ProjectileFrame::face(glm::ivec3 direction) {
    // updateEffectFacing and orthonormalizeRotationColumns(2, 0). Retain
    // the previous side on an axis crossing unless it becomes parallel.
    auto cross = [](glm::ivec3 a, glm::ivec3 b) {
        return glm::ivec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x) >> 12;
    };
    if (direction.x && direction.z)
        right = {direction.z, 0, -direction.x};
    forward = normalizeQ12(direction);
    auto normal = cross(forward, right);
    if (normal == glm::ivec3{})
        normal = cross(forward, forward.x ? glm::ivec3(0, 0, -4096) : glm::ivec3(4096, 0, 0));
    down = normalizeQ12(normal);
    right = cross(down, forward);
}

void Trail::sample(vec3 p, const ProjectileFrame& frame) {
    if (!count)
        return;
    // sampleProjectileTrail runs before incrementing the projectile age.
    if (!(samples++ % 2))
        index = (index + 1) % count;
    auto point = [&](int x, int y) { return p + worldVector(frame.rotate({x, y, -width})); };
    points[index] = {point(-width, 0), point(0, width), point(width, 0)};
}

void Combat::steer(const Scene& s, Shot& shot, std::span<Driver> cars) {
    // The console advances the segment before calculating the next heading.
    if ((shot.age & 1) || shot.variant < 0)
        return;
    auto& def = projectile(shot.variant);
    auto& v = shot.velocity;
    auto pos = shot.position;
    int age = shot.age / 2 - 1;
    bool tracking = shot.target >= 0 && cars[shot.target].vitals.alive();
    glm::ivec3 delta{};
    if (tracking)
        delta = consoleVector(cars[shot.target].pivot(s)) - consoleVector(pos);
    auto forward = shot.frame.forward;
    if (shot.variant == 4 || shot.variant == 8 || shot.variant == 17) {
        // Lateral tracking moves along the previous matrix column. The
        // corrected column controls velocity on the following console tick.
        v = worldVector(scaleQ12(forward, int(shot.speed)));
        auto right = shot.frame.right;
        int offset = (delta.x * right.x + delta.z * right.z) >> 12;
        auto correction = scaleQ12(right, std::clamp(offset, -shot.turn, shot.turn));
        correction.y += 222;
        shot.frame.face(normalizeQ12(forward + correction));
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
        shot.frame.face(normalizeQ12(velocity));
    }
    if (shot.variant == 7 || shot.variant == 23)
        spawnParticle(s, pos, 128, 2, {int(v.x) / 4, 256, int(v.z) / 4});
    shot.trail.sample(pos, shot.frame);
}
} // namespace tm3
