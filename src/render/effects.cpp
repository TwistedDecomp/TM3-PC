#include "render/effects.hpp"
#include <algorithm>
#include <cmath>
namespace tm3 {
namespace {
vec3 unit(vec3 v, vec3 fallback) { return glm::dot(v, v) > .01f ? glm::normalize(v) : fallback; }
void quad(Mesh& mesh, vec3 center, vec3 x, vec3 y, vec3 tint, Sprite tex = {{}, {1, 1}, ~0u}) {
    constexpr glm::vec2 corners[] = {{0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 1}};
    for (auto corner : corners)
        mesh.push_back({center + x * (2 * corner.x - 1) + y * (1 - 2 * corner.y),
                        tex.uv + corner * tex.size - .5f, tint, tex.texture});
}
} // namespace
size_t buildEffects(Mesh& mesh, const Scene& s, const Combat& combat, const Camera& camera) {
    mesh.clear();
    auto right = glm::normalize(glm::cross(camera.forward, camera.up));
    auto up = glm::cross(right, camera.forward);
    for (auto& shot : combat.shots) {
        auto direction = unit(shot.velocity, vec3(0, 0, -1));
        auto side = unit(glm::cross(direction, camera.forward), right);
        float length = shot.slot == -1 ? 56 : 128;
        auto tail = shot.position - direction * length;
        quad(mesh, tail, direction * length, side * (shot.slot == -1 ? 3.f : 9.f), shot.color);
        if (shot.slot < 0)
            continue;
        if (shot.slot == Remote) {
            quad(mesh, shot.position, right * 24.f, up * 24.f, shot.color);
            continue;
        }
        auto x = unit(glm::cross(direction, vec3(0, 1, 0)), right);
        auto rotation = glm::mat3(x, glm::cross(x, direction), -direction);
        for (auto vertex : s.missile) {
            vertex.position = shot.position + rotation * vertex.position;
            mesh.push_back(vertex);
        }
    }
    size_t opaque = mesh.size();
    for (auto& b : combat.bursts) {
        auto& seq = s.effects[b.radius < 50 ? 2 : 0];
        if (seq.empty())
            continue;
        auto frame = seq[seq.size() * b.age / 30];
        float size = b.radius * (.5f + .5f * std::sin(b.age * .105f));
        quad(mesh, b.position, right * size, up * size, vec3(1), frame);
    }
    return opaque;
}
} // namespace tm3
