#include "render/effects.hpp"
#include "render/specials.hpp"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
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
size_t buildEffects(Mesh& mesh, const Scene& s, const Match& match, const Camera& camera) {
    const auto& combat = match.combat;
    mesh.clear();
    auto right = glm::normalize(glm::cross(camera.forward, camera.up));
    auto up = glm::cross(right, camera.forward);
    for (auto& shot : combat.shots) {
        if (shot.variant <= -3 || shot.variant == 16)
            continue;
        if (shot.slot == Remote) {
            auto range = s.pickupRanges[7];
            for (size_t i = range.first; i < range.first + range.count; ++i) {
                auto v = s.pickupModels[i];
                v.position = shot.position + v.position * .35f;
                mesh.push_back(v);
            }
            continue;
        }
        auto direction = unit(shot.velocity, vec3(0, 0, -1));
        auto side = unit(glm::cross(direction, camera.forward), right);
        float length = shot.slot == -1 ? 56 : 128;
        auto tail = shot.position - direction * length;
        quad(mesh, tail, direction * length, side * (shot.slot == -1 ? 3.f : 9.f), shot.color);
        if (shot.slot < 0)
            continue;
        auto x = unit(glm::cross(direction, vec3(0, 1, 0)), right);
        auto rotation = glm::mat3(x, glm::cross(x, direction), -direction);
        for (auto vertex : s.missile) {
            vertex.position = shot.position + rotation * vertex.position;
            mesh.push_back(vertex);
        }
    }
    for (auto& piece : combat.fragments) {
        float t = piece.age * Driver::dt;
        auto rotation = glm::mat3(glm::rotate(glm::mat4(1), t * 4, glm::normalize(vec3(1, 1, 0))));
        for (size_t i = 0; i < piece.range.count; i++) {
            auto vertex = s.terrain[piece.range.first + i];
            vertex.position = piece.center + rotation * (vertex.position - piece.center) +
                              piece.velocity * t - vec3(0, 944 * t * t, 0);
            mesh.push_back(vertex);
        }
    }
    size_t opaque = mesh.size();
    drawSpecials(mesh, s, match, camera);
    for (auto& d : match.drivers)
        if (d.vitals.alive() && d.burning && !s.effects[0].empty()) {
            auto& seq = s.effects[0];
            auto frame = seq[combat.tick / 3 % seq.size()];
            quad(mesh, d.position + d.up * 100.f, right * 90.f, up * 110.f, vec3(.8f, .6f, .6f), frame);
        }
    for (auto& light : s.billboards) {
        float phase = (combat.tick * light.phaseStep % 8192) * .00076699f;
        auto x = right * std::cos(phase) + up * std::sin(phase);
        auto y = up * std::cos(phase) - right * std::sin(phase);
        float intensity = light.blend == 3 ? .25f : 1.f;
        quad(mesh, light.position, x * (light.size.x * .5f), y * (light.size.y * .5f), vec3(intensity),
             light.sprite);
    }
    for (auto& b : combat.bursts) {
        auto& seq = s.effects[b.radius < 50 ? 2 : b.sequence];
        if (seq.empty())
            continue;
        auto frame = seq[seq.size() * b.age / 30];
        float size = b.radius * (.5f + .5f * std::sin(b.age * .105f));
        quad(mesh, b.position, right * size, up * size, vec3(1), frame);
    }
    return opaque;
}
} // namespace tm3
