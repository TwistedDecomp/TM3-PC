#include "render/projectiles.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <numbers>

namespace tm3 {
namespace {
constexpr vec3 up{0, 1, 0};
void shadow(Mesh& mesh, const Scene& scene, const Shot& shot, glm::mat3 basis) {
    bool rain = shot.variant == 7;
    std::array<vec3, 4> corners;
    for (int i = 0; i < 4; i++) {
        auto halfWidth = rain ? (i < 2 ? 50.f : 4.f) : 64.f;
        auto halfLength = rain ? 90.f : 64.f;
        auto& p = corners[i];
        p = shot.position +
            basis * vec3(i % 2 ? halfWidth : -halfWidth, 0, i < 2 ? halfLength : -halfLength);
        auto hit = trace(scene, p, p - up * 16384.f, Trace::Road);
        if (!hit.found)
            return;
        p.y += 2 - 16384 * hit.fraction;
    }
    for (int i : {0, 1, 2, 2, 1, 3})
        mesh.push_back({corners[i], {}, vec3(.06f), ~0u});
}
} // namespace
void drawProjectile(Mesh& mesh, const Scene& scene, const Shot& shot) {
    int v = shot.variant;
    if (v == 3 || v == 4)
        return;
    auto p = shot.position;
    glm::mat3 basis(1);
    if (v >= 0) {
        vec3 right = glm::cross(shot.heading, up);
        right = glm::length(right) > .001f ? glm::normalize(right) : vec3(1, 0, 0);
        basis = {right, glm::cross(right, shot.heading), -shot.heading};
    }
    if (v == 7 || v == 16)
        shadow(mesh, scene, shot, basis);
    if (v == 16)
        return;
    int model = shot.slot == Eye      ? 7
                : shot.slot == Remote ? 5
                : v == 5              ? 8
                : v == 8              ? 4
                : v == 17 || v == 22  ? 3
                : v == 18 || v == 23  ? 1
                : v == 21             ? 6
                                      : 0;
    constexpr float angle = 2 * std::numbers::pi_v<float> / 4096;
    if (model == 3 || model == 6) {
        auto rot = glm::rotate(glm::mat4(1), shot.age * 64 * angle, up);
        if (model == 3)
            rot = glm::rotate(rot, -shot.age * 128 * angle, vec3(1, 0, 0));
        basis *= glm::mat3(rot);
    } else if (model == 8) {
        p.y += 64;
        int step = (std::max(0, int(shot.speed) - 1024) / 1024) * 64 + 32;
        basis *= glm::mat3(glm::rotate(glm::mat4(1), shot.age * .5f * step * angle, vec3(1, 0, 0)));
    }
    for (auto vertex : scene.effectModels[model]) {
        vertex.position = p + basis * vertex.position;
        mesh.push_back(vertex);
    }
}

void drawTrail(Mesh& mesh, const Trail& trail) {
    for (int i = 1; i < trail.count; i++) {
        auto& a = trail.points[(trail.index + i) % trail.count];
        auto& b = trail.points[(trail.index + i + 1) % trail.count];
        auto color = trail.color / float(trail.count - 1);
        auto ribbon = [&](vec3 first, vec3 next) {
            vec3 points[]{first, next, a.top, b.top};
            for (int k : {0, 1, 2, 2, 1, 3})
                mesh.push_back({points[k], {}, color * float(i - 1 + (k & 1)), ~0u});
        };
        ribbon(a.left, b.left);
        ribbon(a.right, b.right);
    }
}
} // namespace tm3
