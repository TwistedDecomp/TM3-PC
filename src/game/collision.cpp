#include "game/collision.hpp"
#include <cmath>
namespace tm3 {
// Front-face segment test against the authored convex collision polygons.
// Like projectSegmentOntoFace mode 0, return only the nearest intersection.
Hit trace(const Scene& s, vec3 from, vec3 to, Trace filter) {
    Hit hit;
    for (const Face& f : s.collision) {
        if (f.frameOwner >= 0 && s.objects[f.frameOwner].state != f.frame)
            continue;
        bool road = f.normal.y >= 0.5f;
        if ((filter == Trace::Road && !road) || (filter == Trace::Barrier && road))
            continue;
        float den = glm::dot(to - from, f.normal);
        if (den >= 0)
            continue;
        float t = glm::dot(f.vertices[0] - from, f.normal) / den;
        if (t < 0 || t > hit.fraction)
            continue;
        auto p = glm::mix(from, to, t);
        bool inside = true;
        for (int i = 0; i < f.count; i++) {
            auto a = f.vertices[i], b = f.vertices[(i + 1) % f.count];
            if (glm::dot(glm::cross(b - a, p - a), f.normal) < -0.01f) {
                inside = false;
                break;
            }
        }
        if (inside)
            hit = {t, f.normal, true, f.surface, f.entry, f.material};
    }
    return hit;
}

float groundHeight(const Scene& s, vec3 from) {
    // traceMapGroundHeight traces to an absolute Y and truncates in PSX coordinates.
    constexpr float bottom = -16384.f;
    auto hit = trace(s, from, {from.x, bottom, from.z});
    return hit.found ? std::ceil(from.y + (bottom - from.y) * hit.fraction) : bottom;
}
} // namespace tm3
