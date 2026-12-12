#include "game/drive.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace tm3 {
namespace {
constexpr float gravity = 0x760;
constexpr vec3 vertical{0, 1, 0};

// Sweep the chassis corners, then project the remaining movement onto
// the barrier as in resolveContactPointCollision. Test the paths from
// the center too so that swinging a bumper into a wall cannot bury it.
vec3 moveBody(const Scene& scene, const DriveSettings& car, vec3 origin, vec3 heading, float height,
              vec3& velocity, float dt) {
    auto right = glm::cross(heading, vertical);
    vec3 motion = velocity * dt;
    for (int pass = 0; pass < 3; ++pass) {
        float fraction = 1;
        vec3 normal{};
        float clearance = 0;
        auto consider = [&](vec3 from, vec3 corner, bool centerSweep = false) {
            auto hit = trace(scene, from, corner + motion, Trace::Barrier);
            if (!hit.found)
                return;
            auto approach = -glm::dot(motion, hit.normal);
            // The rounded world endpoint can cross a diagonal wall even
            // when velocity is tangent. Use the actual sweep fraction in
            // that case. A center-to-bumper ray alone cannot prove travel.
            bool grazing = approach < 0.001f;
            if (grazing && !centerSweep)
                return;
            auto contact = glm::mix(from, corner + motion, hit.fraction);
            auto t = grazing ? hit.fraction : glm::dot(corner - contact, hit.normal) / approach;
            if (t < fraction) {
                fraction = std::max(0.f, t);
                normal = hit.normal;
                clearance = glm::dot(
                    origin + motion * fraction + vertical * (from.y - origin.y) - contact, normal);
            }
        };
        for (float h : {height * 0.35f, height}) {
            auto center = origin + vertical * h;
            // At a narrow corner the bumper may already span both walls.
            // Sweep the center as well so it cannot slip between the faces.
            consider(center, center, true);
            for (int x : {-1, 1})
                for (int z : {-1, 1}) {
                    auto corner = center + right * (x * car.halfTrack) + heading * (z * car.halfLength);
                    consider(corner, corner);
                    consider(center, corner);
                }
        }
        origin += fraction * motion;
        if (fraction == 1)
            break;
        // Keep the next front-face trace on the playable side of the wall.
        // A grazing hit on a long diagonal can round behind its plane.
        if (clearance < .01f)
            origin += normal * .01f;
        motion *= 1 - fraction;
        velocity -= normal * glm::dot(velocity, normal);
        motion -= normal * glm::dot(motion, normal);
        if (glm::dot(motion, motion) < 0.001f)
            break;
    }
    return origin;
}
} // namespace

bool Driver::takeDamage(int amount, int source) {
    if (!vitals.alive())
        return false;
    if (amount < 0)
        vitals.health = std::min(vitals.maximum, vitals.health - amount);
    else if (vitals.damage(amount))
        return true;
    if (model && source == 0)
        playerHits.push_back(amount);
    return false;
}

vec3 Driver::forward() const { return {std::sin(yaw), 0, -std::cos(yaw)}; }

glm::ivec3 Driver::frameTravel() const {
    return frameOrigin ? consoleVector(bodyOrigin()) - consoleVector(*frameOrigin) : glm::ivec3{};
}

vec3 Driver::bodyOrigin() const {
    if (!drillPose)
        return response.active ? position + chassisBasis() * response.origin : position;
    // Keep the upright suspension origin separate from the rotated CAR
    // origin. Both share the same center during capture and recovery.
    auto half = drillPose->halfHeight;
    auto center = consoleVector(position + up * float(half));
    return worldVector(center + scaleQ12(drillPose->rotation.down, half));
}

glm::mat3 Driver::bodyBasis() const {
    if (drillPose)
        return drillPose->rotation.worldBasis();
    return response.active ? chassisBasis() * response.basis : chassisBasis();
}

glm::mat3 Driver::chassisBasis() const {
    auto side = glm::normalize(glm::cross(forward(), up));
    return {side, up, -glm::cross(up, side)};
}

vec3 Driver::aimAxis(bool rear) const {
    auto axis = -bodyBasis()[2];
    return rear ? -axis : axis;
}

vec3 Driver::pivot(const Scene& s) const {
    // vehicle_wheel_update.c adds the shifted half-height vector to the
    // integer body origin. A drill capture already supplies the center.
    int half = int(s.models[model].collisionBox().size().y) / 2;
    if (drillPose)
        return glm::round(position + up * float(half));
    return worldVector(VehicleFrame(*this).world({0, -half, 0}));
}
int Driver::collisionRadius(const Scene& s) const {
    // vehicle_contact_setup.c halves the model diagonal before taking
    // the integer length. The grid uses the unscaled bounds.
    auto size = glm::ivec3(s.models[model].collisionBox().size());
    uint32_t squared = 0;
    for (int i = 0; i < 3; ++i)
        squared += uint32_t(size[i]) * size[i];
    return squareRoot0(squared / 4);
}

bool Driver::touches(const Scene& s, vec3 point, float radius) const {
    // collision_grid.c dispatches only strict sphere overlaps. Projectile
    // contacts requiring a second test use the model faces separately.
    auto delta = pivot(s) - glm::round(point);
    float sum = collisionRadius(s) + radius;
    return glm::dot(delta, delta) < sum * sum;
}

void Driver::reset(const Scene& s, size_t slot, size_t modelIndex) {
    *this = Driver{};
    model = modelIndex;
    if (model)
        inventory.ammo.fill(-1);
    auto& spec = s.models.at(model).vehicle;
    vitals = model ? Vitals{spec.computerHealth, spec.computerHealth, 0} : Vitals{spec.playerHealth};
    spawn = slot % s.spawns.size();
    auto start = s.spawns[spawn];
    yaw = std::atan2(start.direction.x, -start.direction.z);
    auto a = start.position, b = start.position;
    a.y = 16384;
    b.y = -16384;
    auto hit = trace(s, a, b, Trace::Road);
    if (!hit.found)
        throw std::runtime_error("No ground at spawn");
    position = glm::mix(a, b, hit.fraction);
    up = hit.normal;
    suspension.solve(s, spec, forward(), position, velocity, up, 0);
}

void Driver::step(const Scene& s, Controls controls, bool jumpPaid) {
    iconAngle = std::remainder(iconAngle + 34 * (2 * std::numbers::pi_v<float> / 4096),
                               2 * std::numbers::pi_v<float>);
    const auto& car = s.models[model].vehicle;
    int angle = (controls.steer * 0x998000 + 0x20000) >> 18;
    float target = angle * (2 * std::numbers::pi_v<float> / 4096);
    steering += std::clamp(target - steering, -0.085f, 0.085f);
    float acceleration = transmission.step(car, controls, speed, model != 0);
    // vehicle_wheel_update.c saves the previous transform for contacts.
    // Two PC steps span that interval, including intervening pair corrections.
    auto origin = bodyOrigin();
    frameOrigin = lastStepOrigin.value_or(origin);
    lastStepOrigin = origin;
    if (drillPose && drillPose->held) {
        // updateVehicleDrill places all eight contacts on the next full
        // tick. Upright wheel probes would drive the car off the drill.
        jumpHeld = controls.jump;
        specialEnergy = std::min(energyLimit, specialEnergy + 1);
        suspension = {};
        frontMotion = {};
        return;
    }
    VehicleFrame startFrame(*this);
    auto heading = forward();
    if (suspension.grounded) {
        auto lateral = glm::cross(heading, vertical);
        float slip = glm::dot(velocity, lateral);
        float traction = gravity * suspension.grip;
        float sideLimit = std::abs(slip) > traction * dt ? gravity * suspension.slidingGrip : traction;
        velocity -= lateral * std::clamp(slip, -sideLimit * dt, sideLimit * dt);
        if (controls.brake || (!transmission.boosting && controls.throttle == controls.reverse)) {
            float drag = std::min(traction, controls.brake ? 7200.f : 1100.f);
            velocity -= heading * std::clamp(speed, -dt * drag, dt * drag);
        } else {
            velocity += heading * (std::clamp(acceleration, -traction, traction) * dt);
        }
        velocity *= 1 - suspension.drag * dt;
        float turn = steering * std::clamp(speed / 750.f, -1.f, 1.f) * 2.25f;
        yaw += turn * dt * std::min(1.f, suspension.grip / 3.f);
        // The original adds one tick of mass * 0x8fc0 to all eight contacts.
        if ((jumpPaid || (controls.jump && !jumpHeld && specialEnergy >= 400)) &&
            suspension.grounded >= 3) {
            velocity += up * (0x8fc0 / 30.f);
            vibrate(19);
            if (!jumpPaid)
                specialEnergy -= 400;
        }
    }
    if (transmission.boosting)
        vibrate(20);
    jumpHeld = controls.jump;
    specialEnergy = std::min(energyLimit, specialEnergy + 1);
    velocity.y -= gravity * dt;
    auto along = glm::dot(velocity, heading);
    velocity += heading * (std::clamp(along, -2600.f, 6200.f) - along);
    auto previous = position;
    float height = std::max(48.f, s.models[model].extent.y);
    position = moveBody(s, car, position, forward(), height, velocity, dt);
    auto beforeSprings = position;
    suspension.solve(s, car, forward(), position, velocity, up, dt);
    // After a hard launch or on a steep bank both axles can miss the
    // road. Sweep the underside, allowing the same 12 units as the springs.
    vec3 support = suspension.normal;
    if (suspension.grounded < 4) {
        auto lift = vertical * 12.f;
        auto start = previous + vertical * std::min(height, 64.f);
        auto hit = trace(s, start, position + lift, Trace::Road);
        if (hit.found) {
            auto contact = glm::mix(start, position + lift, hit.fraction);
            position.y += glm::dot(contact - position - lift, hit.normal) / hit.normal.y;
            float inward = std::min(0.f, glm::dot(velocity, hit.normal));
            // When the front axle misses a steep bank the rear wheels
            // can still touch flat road. Remove the inward component along
            // the bank normal to avoid duplicating forward speed as lift.
            velocity -= inward * hit.normal;
            support = hit.normal;
            suspension.fatal |= hit.surface == 7;
        }
    }
    // Suspension lift happens after the body sweep. Where a bank meets
    // a ceiling, keep tangential movement and allow backing down the bank.
    if (position.y > beforeSprings.y) {
        auto top = position + vertical * height;
        auto roof = trace(s, beforeSprings, top, Trace::Barrier);
        if (roof.found && roof.normal.y < 0) {
            auto contact = glm::mix(beforeSprings, top, roof.fraction);
            vec3 side{roof.normal.x, 0, roof.normal.z};
            float lateral = glm::dot(side, side);
            if (suspension.grounded && lateral > .5f) {
                // A steep overhang can wedge the car against the road.
                // Resolve along the wall's horizontal normal so the next
                // wheel probes still start above the supporting surface.
                float depth = glm::dot(contact - top, roof.normal);
                position += side * ((depth + .01f) / lateral);
                velocity -= side * (std::min(0.f, glm::dot(velocity, side)) / lateral);
            } else {
                position.y = contact.y - height;
                velocity.y = std::min(0.f, velocity.y);
                vec3 downhill{support.x, 0, support.z};
                if (glm::length(downhill) > .001f) {
                    downhill = glm::normalize(downhill);
                    position -= downhill * std::min(0.f, glm::dot(position - previous, downhill));
                    velocity -= downhill * std::min(0.f, glm::dot(velocity, downhill));
                }
            }
        }
    }
    // Measure the steering and road contribution before the spring step.
    // projectedSpeed adds each front contact's relative velocity separately.
    VehicleFrame endFrame(*this);
    auto points = upperContacts(s.models[model], false);
    for (size_t i = 0; i < points.size(); ++i)
        frontMotion[i] = (endFrame.rotateQ12(points[i]) - startFrame.rotateQ12(points[i])) * 60;
    response.advance(s.models[model], suspension.supported);
    speed = glm::dot(velocity, forward());
    if (frozen)
        spin.fill(0);
    else
        for (int i = 0; i < 4; i++)
            spin[i] = std::remainder(spin[i] - speed * dt / car.radii[i], 2 * std::numbers::pi_v<float>);
    fallen = position.y < -16000 || suspension.fatal;
}
} // namespace tm3
