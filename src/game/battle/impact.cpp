#include "game/battle/impact.hpp"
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
int impactDamage(const DriveSettings& source, const DriveSettings& target, int travel) {
    int coefficient = (source.impactDealt * target.impactReceived + 2048) >> 12;
    return 4 * ((coefficient * travel + 2048) >> 12);
}
} // namespace
bool resolveImpact(const Scene& s, Driver& a, Driver& b, bool sustained) {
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
    a.position -= normal * (overlap * 0.5f);
    b.position += normal * (overlap * 0.5f);
    float closing = glm::dot(a.velocity - b.velocity, normal);
    if (closing <= 0)
        return true;
    if (!sustained) {
        // Collision damage uses relative travel over a console frame.
        int travel = std::lround(closing / 30);
        a.vitals.damage(impactDamage(second.settings, first.settings, travel));
        b.vitals.damage(impactDamage(first.settings, second.settings, travel));
    }
    vec3 impulse = normal * (closing * (1 + 0x100 / 4096.f) * 0.5f);
    a.velocity -= impulse;
    b.velocity += impulse;
    a.speed = glm::dot(a.forward(), a.velocity);
    b.speed = glm::dot(b.forward(), b.velocity);
    return true;
}
} // namespace tm3
