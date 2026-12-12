#include "game/battle/impact.hpp"
#include "game/battle/contact.hpp"
#include <algorithm>
#include <cmath>
namespace tm3 {
namespace {
struct Footprint {
    vec3 right, forward;
    const DriveSettings& settings;
    Footprint(const Driver& d, const CarModel& model)
        : right(glm::cross(d.forward(), vec3(0, 1, 0))), forward(d.forward()), settings(model.vehicle) {}
    float project(vec3 axis) const {
        return settings.halfTrack * std::abs(glm::dot(right, axis)) +
               settings.halfLength * std::abs(glm::dot(forward, axis));
    }
};
// Pair separation happens after the suspension step. Keep a hard sideways
// push from burying the chassis beyond the next tick's wheel probes.
void separate(const Scene& scene, Driver& car, vec3 motion) {
    vec3 start = car.position + vec3(0, 40, 0);
    auto hit = trace(scene, start, start + motion);
    if (hit.found && hit.normal.y >= .5f)
        motion.y -= glm::dot(motion, hit.normal) * (1 - hit.fraction) / hit.normal.y;
    // Check the upper chassis after lifting over the bank. Keep the lower
    // barrier hit too, since an endpoint on the plane can round through it.
    auto pivot = car.position + vec3(0, 80, 0);
    auto barrier = trace(scene, pivot, pivot + motion, Trace::Barrier);
    // A bank can overhang the road. Keep the roof on the same side of
    // its face as the upper sweep used by moveBody on the following step.
    float height = scene.models[car.model].extent.y;
    if (height > 80) {
        auto top = car.position + vec3(0, height, 0);
        auto roof = trace(scene, top, top + motion, Trace::Barrier);
        if (roof.found && roof.fraction <= barrier.fraction)
            barrier = roof;
    }
    if (hit.found && hit.normal.y < .5f && hit.fraction <= barrier.fraction)
        barrier = hit;
    if (barrier.found) {
        // Leave clearance along the incoming path. Stepping out along the
        // normal can push the vehicle through the other wall in a corner.
        float approach = -glm::dot(motion, barrier.normal);
        if (barrier.fraction * approach <= 8.f)
            return;
        motion *= barrier.fraction - 8.f / approach;
    }
    car.position += motion;
}
int impactDamage(const DriveSettings& source, const DriveSettings& target, int travel) {
    int coefficient = (source.impactDealt * target.impactReceived + 2048) >> 12;
    return 4 * ((coefficient * travel + 2048) >> 12);
}
} // namespace
bool resolveImpact(const Scene& s, Driver& a, Driver& b, bool sustained,
                   std::span<SpecialEffect> effects, std::vector<SoundEvent>* sounds) {
    if (!a.vitals.alive() || !b.vitals.alive())
        return false;
    auto& ma = s.models[a.model];
    auto& mb = s.models[b.model];
    vec3 delta = b.position - a.position;
    if (delta.y > ma.extent.y || -delta.y > mb.extent.y)
        return false;
    Footprint first(a, ma), second(b, mb);
    float overlap = 1e9f;
    vec3 normal{};
    for (auto axis : {first.right, first.forward, second.right, second.forward}) {
        float along = glm::dot(delta, axis);
        float depth = first.project(axis) + second.project(axis) - std::abs(along);
        if (depth <= 0)
            return false;
        if (depth < overlap) {
            overlap = depth;
            normal = along < 0 ? -axis : axis;
        }
    }
    bool preserve = contactAttack(s, a, b, effects);
    preserve |= contactAttack(s, b, a, effects);
    if (!sustained) {
        // vehicle_pair_collision.c measures the travel along the line of
        // centers before separation, even when Auger preserves both impulses.
        auto firstOrigin = consoleVector(a.bodyOrigin());
        auto secondOrigin = consoleVector(b.bodyOrigin());
        auto direction = normalizeQ12(firstOrigin - secondOrigin);
        auto relative = a.frameTravel() - b.frameTravel();
        int dot = 0;
        for (int i = 0; i < 3; ++i)
            dot += int16_t(relative[i]) * direction[i];
        int travel = std::abs(dot >> 12);
        int preset = travel < 43 ? 7 : travel < 85 ? 8 : travel < 128 ? 9 : 10;
        if (sounds) {
            // vehicle_pair_collision.c scales the crash sample by relative travel.
            auto point = worldVector((firstOrigin + secondOrigin) / 2);
            sounds->push_back({29, 0x51c, point, 0, travel * 8, SoundKind::Burst});
        }
        a.vibrate(preset);
        b.vibrate(preset);
        a.takeDamage(impactDamage(second.settings, first.settings, travel), int(b.model));
        b.takeDamage(impactDamage(first.settings, second.settings, travel), int(a.model));
    }
    if (preserve)
        return true;
    separate(s, a, -normal * (overlap * 0.5f));
    separate(s, b, normal * (overlap * 0.5f));
    float closing = glm::dot(a.velocity - b.velocity, normal);
    if (closing <= 0)
        return true;
    vec3 impulse = normal * (closing * (1 + 0x100 / 4096.f) * 0.5f);
    a.velocity -= impulse;
    b.velocity += impulse;
    a.speed = glm::dot(a.forward(), a.velocity);
    b.speed = glm::dot(b.forward(), b.velocity);
    return true;
}
} // namespace tm3
