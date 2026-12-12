#include "render/specials.hpp"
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
void circle(Mesh& mesh, vec3 center, float radius, vec3 x, vec3 y, float width, vec3 color,
            float phase = 0) {
    constexpr int sides = 36;
    auto previous = center + x * radius;
    for (int i = 1; i <= sides; i++) {
        float angle = i * (2 * std::numbers::pi_v<float> / sides);
        auto ray = x * std::cos(angle) + y * std::sin(angle);
        auto p = center + ray * radius;
        strip(mesh, previous, p, ray * width, color * (.75f + .25f * std::cos(angle * 3 + phase)));
        previous = p;
    }
}
// drawRingEffect joins 32 outer points to a raised inner edge. Axel's
// inner radius is zero, so those segments meet at a single peak.
void drawRing(Mesh& mesh, const Scene& s, const SpecialEffect& e) {
    if (!e.radius)
        return;
    auto tone = glm::max(vec3(0), e.color - glm::floor(e.color / (e.duration * .5f)) * float(e.age / 2));
    Sprite sprite{{}, {1, 1}, ~0u};
    if (e.texture >= 0 && !s.effects[e.texture].empty())
        sprite = s.effects[e.texture].front();
    tone /= sprite.texture == ~0u ? 255.f : 128.f;
    auto x = glm::normalize(glm::cross(e.normal, vec3(0, 0, 1)));
    auto z = glm::cross(x, e.normal);
    auto edge = [&](int i) {
        auto a = i * (2 * std::numbers::pi_v<float> / 32);
        return (x * std::cos(a) + z * std::sin(a)) * float(e.radius);
    };
    float inner = e.kind == Effect::Ring ? 0.f : .25f;
    auto center = e.position + e.normal * float(e.height);
    auto a = edge(0);
    for (int i = 1; i <= 32; ++i) {
        auto b = edge(i);
        vec3 points[]{e.position + a, e.position + b, center + a * inner, center + b * inner};
        for (int k : {0, 1, 2, 2, 1, 3}) {
            auto uv = sprite.uv + sprite.size * glm::vec2(k & 1, k >> 1) - .5f;
            mesh.push_back({points[k], uv, tone, sprite.texture});
        }
        a = b;
    }
}
} // namespace
void drawSpecials(Mesh& mesh, const Scene& s, const Match& match, const Camera& camera) {
    const auto& combat = match.combat;
    auto right = glm::normalize(glm::cross(camera.forward, camera.up));
    auto vertical = glm::cross(right, camera.forward);
    for (auto& effect : combat.specials) {
        auto center = effect.position + up * 45.f;
        if (effect.kind == Effect::Vortex) {
            float size = std::min(1.f, .125f + effect.age / 150.f);
            for (int i = 0; i < 8; ++i) {
                float phase = effect.age * .22f + i * .8f;
                float radius = size * (500 - i * 56);
                auto p = center + up * (i * 32.f);
                circle(mesh, p, radius, {1, 0, 0}, {0, 0, 1}, 12, {.04f, .32f, .5f}, phase);
            }
        } else if (effect.kind == Effect::Ring || effect.kind == Effect::Blast) {
            drawRing(mesh, s, effect);
        } else if (effect.kind == Effect::Arc) {
            for (size_t i = 0; i < match.drivers.size(); i++)
                if (effect.touched & (1u << i)) {
                    auto end = match.drivers[i].position + up * 80.f;
                    auto prev = center;
                    for (int j = 1; j <= 15; j++) {
                        auto p = glm::mix(center, end, j / 15.f);
                        if (j < 15)
                            p += vertical * (48 * std::sin(j * 8.5f + effect.age)) +
                                 right * (40 * std::cos(j * 2.f + effect.age));
                        strip(mesh, prev, p, right * 6.f, {.3f, .6f, 1});
                        strip(mesh, prev, p, vertical * 5.f, {.4f, .8f, 1});
                        prev = p;
                    }
                }
        }
    }
    for (auto& shot : combat.shots) {
        if (shot.variant == -4) {
            auto side = glm::normalize(glm::cross(shot.velocity, up));
            circle(mesh, shot.position, 80.f + shot.age * 2.f, side, up, 5, shot.color);
        } else if (shot.variant == -3) {
            float radius = 40.f;
            circle(mesh, shot.position, radius, right, vertical, radius * .6f, shot.color);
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
