#include "game/battle/contact.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>
#include <cmath>
#include <glm/gtc/quaternion.hpp>

namespace tm3 {
int distance3D(vec3 delta) {
    // approximateDistance3D weights the three sorted components.
    std::array<int, 3> v{std::abs(int(delta.x)), std::abs(int(delta.y)), std::abs(int(delta.z))};
    std::sort(v.begin(), v.end());
    return v[2] + v[1] / 2 + v[0] / 4;
}
namespace {
bool frontFace(const Scene& scene, const Driver& source, const Driver& other) {
    // tryAcquireDrillTarget casts from the actual bounds center in CAR
    // space. intersectVehicleBoxFace selects the greatest Q18 backtrack,
    // preferring Z on a tie.
    auto bounds = scene.models[source.model].collisionBox();
    auto a = consoleVector(bounds.low), b = consoleVector(bounds.high);
    auto low = glm::min(a, b), high = glm::max(a, b);
    auto center = (low + high) / 2;
    auto point = VehicleFrame(source).local(consoleVector(other.pivot(scene)));
    auto direction = normalizeQ12(point - center);
    auto end = center + direction;
    int largest = -1;
    bool front = false;
    for (int i = 0; i < 3; ++i) {
        int excess = end[i] - std::clamp(end[i], low[i], high[i]);
        if (!excess || !direction[i])
            continue;
        int fraction = excess * 0x40000 / direction[i];
        if (fraction >= largest) {
            largest = fraction;
            front = i == 2 && excess > 0;
        }
    }
    return front;
}

bool closing(const Driver& attacker, const Driver& other, bool reverse) {
    // applyLungeHit uses signed whole-coordinate travel and the complete
    // third matrix column, including the vertical component on a bank.
    auto axis = VehicleFrame(attacker).forward;
    if (reverse)
        axis = -axis;
    auto along = [&](glm::ivec3 v) {
        return axis.x * int16_t(v.x) + axis.y * int16_t(v.y) + axis.z * int16_t(v.z);
    };
    auto motion = attacker.frameTravel();
    return along(motion) > 0 && along(motion - other.frameTravel()) > 0;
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
        if (effect.kind == Effect::Lunge && !(effect.touched & (1u << other.model)) &&
            closing(attacker, other, effect.reverse)) {
            other.takeDamage(600, int(attacker.model));
            effect.touched |= 1u << other.model;
        }
    }
    // The last drill update removes the effect before pair separation.
    // Its final pose still owns the contacts until the next update.
    return other.drillPose && other.drillPose->held && other.drillPose->owner == attacker.model;
}

namespace {
glm::ivec3 drillPivot(const CarModel& model, const VehicleFrame& frame) {
    // findVehicleModelPart always reads the high-detail list, even when damaged.
    for (const auto& part : model.parts)
        if (part.kind == 4)
            return frame.world(consoleVector(part.origin));
    return frame.world({0, -int(model.extent.y / 2), int(model.extent.z)});
}

void sweepContacts(const Scene& scene, Driver& target, const VehicleFrame& previous) {
    const auto& car = scene.models[target.model];
    int bottom = -int(car.collisionBox().low.y);
    // The original resolves each corner separately. Use each swept contact
    // to constrain the PC chassis as a whole while it is on the drill.
    for (bool rear : {false, true})
        for (auto top : upperContacts(car, rear))
            for (int y : {bottom, top.y}) {
                glm::ivec3 local{top.x, y, top.z};
                vec3 start = worldVector(previous.world(local));
                vec3 end = worldVector(VehicleFrame(target).world(local));
                auto hit = traceMapSegment(scene, start, end);
                if (!hit.found)
                    continue;
                if (hit.surface == 7) {
                    target.fallen = true;
                    target.vitals.damage(target.vitals.health);
                    return;
                }
                float depth = glm::dot(start - end, hit.normal) * (1.f - hit.fraction);
                // A road contact lifts the chassis without sliding the
                // drill pivot downhill. Walls still constrain lateral travel.
                if (hit.normal.y >= .5f)
                    target.position.y += depth / hit.normal.y;
                else
                    target.position += hit.normal * depth;
                target.velocity -= hit.normal * std::min(0.f, glm::dot(target.velocity, hit.normal));
            }
}

void turnTarget(const Scene& scene, const Driver& owner, Driver& target, int speed) {
    VehicleFrame drill(owner), previous(target);
    auto pivot = drillPivot(scene.models[owner.model], drill);
    int half = int(scene.models[target.model].collisionBox().size().y) / 2;
    RotationQ12 rotation = previous;
    rotation.turnAbout(drill.forward, speed);
    target.response = {};
    target.drillPose = Driver::DrillPose{rotation, half, owner.model};
    target.position = worldVector(pivot) - target.up * float(half);
    sweepContacts(scene, target, previous);
}

void settle(Driver& target) {
    // The suspension still uses an upright base. Ease back to its orientation
    // after release, keeping the body and hitbox together during recovery.
    auto pose = *target.drillPose;
    target.drillPose.reset();
    auto from = glm::normalize(glm::quat_cast(pose.rotation.worldBasis()));
    auto to = glm::normalize(glm::quat_cast(target.bodyBasis()));
    float remaining = 2.f * std::acos(std::min(1.f, std::abs(glm::dot(from, to))));
    if (remaining <= .13f)
        return;
    auto basis = glm::mat3_cast(glm::slerp(from, to, .13f / remaining));
    pose.rotation.right = consoleVector(basis[0] * 4096.f);
    pose.rotation.down = consoleVector(basis[1] * -4096.f);
    pose.rotation.forward = consoleVector(basis[2] * -4096.f);
    target.drillPose = pose;
}
} // namespace

void advanceContactAttacks(const Scene& scene, std::span<Driver> cars,
                           std::span<SpecialEffect> effects) {
    for (auto& d : cars) {
        ++d.parts.frames;
        if (d.drillPose)
            d.drillPose->held = false;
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
            auto distance = consoleVector(target.bodyOrigin()) - consoleVector(owner.bodyOrigin());
            if (!target.vitals.alive() || distance3D(vec3(distance)) > 1024 ||
                (tick && target.takeDamage(15, e.owner))) {
                e.captured = -1;
            } else if (tick) {
                int phase = roundQ12(part.drillAngle * 6144);
                part.drillSpeed += roundQ12(204 * cosSinQ12(phase).y) - 204;
                turnTarget(scene, owner, target, part.drillSpeed);
            } else if (target.drillPose) {
                target.drillPose->held = true;
            }
        }
        if (tick)
            part.drillAngle = (part.drillAngle + part.drillSpeed) & 4095;
    }
    for (auto& d : cars)
        if (d.drillPose && !d.drillPose->held)
            settle(d);
}
} // namespace tm3
