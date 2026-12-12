#include "game/collision.hpp"
namespace tm3 {
// Front-face segment test against the authored convex collision polygons.
// Like projectSegmentOntoFace mode 0, return only the nearest intersection.
Hit trace(const Scene& s, vec3 from, vec3 to) {
    Hit hit;
    for (const Face& f : s.collision) {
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
            hit = {t, f.normal, true};
    }
    return hit;
}

} // namespace tm3
