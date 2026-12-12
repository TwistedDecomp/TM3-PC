#include "render/specials.hpp"
#include "game/battle/fixed.hpp"
#include <cmath>
#include <numbers>
namespace tm3 {
namespace {
constexpr vec3 up{0, 1, 0};
void strip(Mesh& mesh, vec3 a, vec3 b, vec3 halfWidth, vec3 color) {
    for (auto v :
         {a - halfWidth, a + halfWidth, b - halfWidth, b - halfWidth, a + halfWidth, b + halfWidth})
        mesh.push_back({v, {}, color, ~0u});
}
// drawSubdividedStrip splits both edges at integer midpoints, far half first.
void drawBeam(Mesh& mesh, const Sprite& sprite, vec3 a, vec3 b, vec3 c, vec3 d) {
    if (vectorLength(consoleVector(b - a)) / 2 > 512) {
        auto left = glm::trunc((a + b) * .5f);
        auto right = glm::trunc((c + d) * .5f);
        drawBeam(mesh, sprite, left, b, right, d);
        drawBeam(mesh, sprite, a, left, c, right);
        return;
    }
    vec3 points[]{a, b, c, d};
    for (int k : {0, 1, 2, 2, 1, 3}) {
        auto uv = sprite.uv + sprite.size * glm::vec2(k & 1, k >> 1) - .5f;
        mesh.push_back({points[k], uv, vec3(88 / 128.f), sprite.texture});
    }
}
// drawRingEffect joins 32 outer points to a raised inner edge. Axel's
// inner radius is zero, so those segments meet at a single peak.
void drawRing(Mesh& mesh, const Scene& s, const SpecialEffect& e) {
    if (!e.radius)
        return;
    auto tone = glm::max(vec3(0), e.color - glm::floor(e.color / (e.duration * .5f)) * float(e.age / 2));
    Sprite sprite{{}, {1, 1}, ~0u};
    if (e.texture >= 0 && !s.effectSprites[e.texture].empty())
        sprite = s.effectSprites[e.texture].front();
    tone /= sprite.texture == ~0u ? 255.f : 128.f;
    auto basis = e.frame.worldBasis();
    auto edge = [&](int i, int radius) {
        auto point = cosSinQ12(i * 128) * radius;
        // initializeMovingRing negates sine before the signed Q12 rounding.
        return basis * worldVector({roundQ12(point.x), 0, roundQ12(-point.y)});
    };
    int inner = roundQ12(e.radiusScale * e.radius);
    auto center = e.position + basis[1] * float(e.height);
    for (int i = 0; i < 32; ++i) {
        vec3 points[]{e.position + edge(i, e.radius), e.position + edge(i + 1, e.radius),
                      center + edge(i, inner), center + edge(i + 1, inner)};
        for (int k : {0, 1, 2, 2, 1, 3}) {
            auto uv = sprite.uv + sprite.size * glm::vec2(k & 1, k >> 1) - .5f;
            mesh.push_back({points[k], uv, tone, sprite.texture});
        }
    }
}
} // namespace
void drawSpecials(Mesh& mesh, const Scene& s, const Match& match, const Camera& camera) {
    const auto& combat = match.combat;
    auto right = glm::normalize(glm::cross(camera.forward, camera.up));
    auto vertical = glm::cross(right, camera.forward);
    if (!s.effectSprites[7].empty()) {
        auto sprite = s.effectSprites[7].front();
        for (auto& beam : combat.beams)
            drawBeam(mesh, sprite, beam.start + beam.left, beam.end + beam.left, beam.start + beam.right,
                     beam.end + beam.right);
    }
    for (auto& vortex : combat.vortices) {
        float c = std::cos(vortex.yaw), t = std::sin(vortex.yaw);
        for (auto vertex : s.effectModels[2]) {
            auto p = vertex.position;
            vertex.position =
                vortex.position + vec3(c * p.x - t * p.z, p.y, t * p.x + c * p.z) * vortex.scale;
            vertex.color = vortex.color;
            mesh.push_back(vertex);
        }
    }
    for (auto& effect : combat.specials)
        if (effect.kind == Effect::Ring || effect.kind == Effect::Blast)
            drawRing(mesh, s, effect);
    if (!s.effectSprites[3].empty()) {
        auto tex = s.effectSprites[3].front();
        for (auto& node : combat.arcs)
            for (auto& link : node.links)
                for (int i = 1; i < link.count; ++i) {
                    auto a = link.points[i - 1], b = link.points[i];
                    vec3 points[]{a, i == 1 ? a : a + link.edge, b, b + link.edge};
                    for (int k : {0, 1, 2, 2, 1, 3}) {
                        auto uv = tex.uv + tex.size * glm::vec2(k & 1, k >> 1) - .5f;
                        mesh.push_back({points[k], uv, vec3(1), tex.texture});
                    }
                }
    }
    for (auto& d : match.drivers) {
        if (!d.vitals.alive() || (!d.model && camera.view == View::InCar))
            continue;
        auto& car = s.models[d.model];
        auto forward = d.forward();
        auto side = glm::cross(forward, up);
        if (d.transmission.boosting) {
            auto rear = d.position - forward * car.extent.z + up * 36.f;
            for (int sign : {-1, 1}) {
                vec3 origin = rear + side * (sign * car.extent.x * .55f);
                vec3 tip = origin - forward * (110.f + 25.f * std::sin(float(combat.tick)));
                strip(mesh, origin, tip, vertical * 9.f, {.25f, .55f, 1});
                strip(mesh, origin, tip, side * 9.f, {.6f, .6f, 1});
            }
        }
    }
}
} // namespace tm3
