#include "render/projectiles.hpp"
#include "game/battle/fixed.hpp"
#include "game/camera.hpp"
#include <algorithm>
#include <cmath>

namespace tm3 {

// drawProjectedLine draws the last completed tick, from the yellow
// endpoint back to the red start. Use a screen-space normal so each end
// stays one pixel wide at the original 240-line viewport height.
void drawBulletLine(Mesh& mesh, const Shot& shot, const Camera& camera) {
    if (shot.age < 2)
        return;
    auto a = shot.lineStart - camera.eye;
    auto b = shot.lineEnd - camera.eye;
    float z0 = glm::dot(a, camera.forward), z1 = glm::dot(b, camera.forward);
    if (z0 < 4 || z1 < 4)
        return;
    auto right = glm::normalize(glm::cross(camera.forward, camera.up));
    auto up = glm::cross(right, camera.forward);
    auto delta = b / z1 - a / z0;
    auto normal = right * glm::dot(delta, up) - up * glm::dot(delta, right);
    float halfPixel = std::tan(glm::radians(Camera::verticalFov * .5f)) / 240.f;
    auto start = shot.lineStart, end = shot.lineEnd;
    if (glm::length(normal) < .000001f) {
        // A shot directly along the view axis projects to one pixel.
        normal = right;
        start -= up * (halfPixel * z0);
        end += up * (halfPixel * z1);
    }
    normal = glm::normalize(normal) * halfPixel;
    for (int k : {0, 1, 2, 1, 3, 2}) {
        bool head = k & 1;
        vec3 p = head ? end : start;
        auto offset = normal * (head ? z1 : z0);
        mesh.push_back({p + (k & 2 ? offset : -offset), {}, {1, head ? 1.f : 0.f, 0}, ~0u});
    }
}

void drawProjectileShadow(Mesh& mesh, const Scene& scene, const Shot& shot) {
    bool rain = shot.variant == 7;
    if (!rain && shot.variant != 16)
        return;
    auto center = consoleVector(shot.position);
    std::array<vec3, 4> corners;
    for (int i = 0; i < 4; ++i) {
        int halfWidth = rain ? (i < 2 ? 50 : 4) : 64;
        int halfLength = rain ? 90 : 64;
        int x = i % 2 ? halfWidth : -halfWidth;
        int z = i < 2 ? -halfLength : halfLength;
        auto& p = corners[i];
        p = worldVector(center + shot.frame.rotate({x, 0, z}));
        float ground = groundHeight(scene, p);
        if (ground <= -16384)
            return;
        p.y = ground + 2; // OpenGL depth bias in world units
    }
    for (int i : {0, 1, 2, 2, 1, 3})
        mesh.push_back({corners[i], {}, vec3(16 / 255.f), ~0u});
}

void drawProjectile(Mesh& mesh, const Scene& scene, const Shot& shot) {
    int v = shot.variant;
    if (v == 3 || v == 4 || v == 16)
        return;
    auto p = shot.position;
    auto frame = shot.frame;
    int model = shot.slot == Eye      ? 7
                : shot.slot == Remote ? 5
                : v == 5              ? 8
                : v == 8              ? 4
                : shot.tumbling()     ? 3
                : v == 18 || v == 23  ? 1
                : v == 21             ? 6
                                      : 0;
    // Roadkill, Primeval and Flower Power spin a copy of the matrix.
    // Ricochet carries its rotated frame forward between console ticks.
    int age = shot.age / 2;
    if (shot.tumbling() || model == 6) {
        frame.rotateY(age * 128);
        if (shot.tumbling())
            frame.rotateX(-age * 256);
    } else if (model == 8)
        p = shot.contactCenter;
    auto basis = frame.worldBasis();
    for (auto vertex : scene.effectModels[model]) {
        vertex.position = p + basis * vertex.position;
        mesh.push_back(vertex);
    }
}

void drawProjectileFlame(Mesh& mesh, const Scene& scene, const Shot& shot, vec3 tint) {
    // entity_render.c draws one plane for Rain drops and two for Napalm
    // and Freeze. The frame counter advances before incrementing its timer.
    const auto& frames = scene.effects[3];
    if (frames.empty())
        return;
    int frame = shot.variant == 3 ? 0 : std::max(0, shot.age - 2) / 4;
    auto& sprite = frames[frame % frames.size()];
    int planes = shot.variant == -5 ? 1 : 2;
    for (int plane = 0; plane < planes; ++plane) {
        for (int i : {0, 1, 2, 2, 1, 3}) {
            int side = i % 2 ? 70 : -70;
            glm::ivec3 offset(plane ? 0 : side, plane ? -side : 0, i < 2 ? -400 : 0);
            auto p = shot.position + worldVector(shot.frame.rotate(offset));
            mesh.push_back({p, sprite.uv[i], tint, sprite.texture});
        }
    }
}

void drawTrail(Mesh& mesh, const Trail& trail) {
    for (int i = 1; i < trail.count; i++) {
        auto& a = trail.points[(trail.index + i) % trail.count];
        auto& b = trail.points[(trail.index + i + 1) % trail.count];
        auto color = vec3(trail.colorStep) / 255.f;
        auto ribbon = [&](vec3 first, vec3 next, vec3 lower, vec3 lowerNext) {
            vec3 points[]{first, next, lower, lowerNext};
            for (int k : {0, 1, 2, 2, 1, 3})
                mesh.push_back({points[k], {}, color * float(i - 1 + (k & 1)), ~0u});
        };
        ribbon(a.top, b.top, a.right, b.right);
        ribbon(a.left, b.left, a.top, b.top);
    }
}
} // namespace tm3
