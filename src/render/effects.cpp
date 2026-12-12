#include "render/effects.hpp"
#include "game/battle/flight.hpp"
#include "render/projectiles.hpp"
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
EffectRanges buildEffects(Mesh& mesh, const Scene& s, const Match& match, const Camera& camera) {
    const auto& combat = match.combat;
    mesh.clear();
    auto right = glm::normalize(glm::cross(camera.forward, camera.up));
    auto up = glm::cross(right, camera.forward);
    if (!s.radarDish.empty()) {
        auto forward = combat.radarDirection;
        auto x = unit(glm::cross(forward, vec3(0, 1, 0)), vec3(1, 0, 0));
        glm::mat3 rotation(x, glm::cross(x, forward), -forward);
        for (auto v : s.radarDish) {
            v.position = s.radarPivot + rotation * v.position;
            mesh.push_back(v);
        }
    }
    for (auto& shot : combat.shots) {
        if (shot.variant <= -3 || shot.variant == 16)
            continue;
        if (shot.slot >= 0) {
            drawProjectile(mesh, s, shot);
            continue;
        }
        auto direction = unit(shot.velocity, vec3(0, 0, -1));
        auto side = unit(glm::cross(direction, camera.eye - shot.position), right);
        // drawProjectedLine spans one console frame and fades red to yellow.
        auto step = bulletStep(shot.velocity);
        float width = std::max(1.f, glm::distance(camera.eye, shot.position) / 430);
        for (auto corner : {0, 1, 2, 1, 3, 2}) {
            bool head = corner & 1;
            auto at = shot.position - (head ? 0.f : 2.f) * step;
            mesh.push_back(
                {at + side * (corner < 2 ? -width : width), {}, {1, head ? 1.f : 0.f, 0}, ~0u});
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
    for (auto& p : combat.triangles) {
        auto a = p.angle * glm::radians(360.f / 4096);
        auto rotation = glm::rotate(glm::rotate(glm::mat4(1), a, vec3(1, 0, 0)), -a, vec3(0, 1, 0));
        for (auto offset : {vec3(-16, 16, 0), vec3(16, 16, 0), vec3(-16, -16, 0)})
            mesh.push_back({p.position + glm::mat3(rotation) * offset, {}, vec3(36 / 255.f, 0, 0), ~0u});
    }
    size_t opaque = mesh.size();
    for (const auto& shot : combat.shots)
        drawProjectileShadow(mesh, s, shot);
    size_t shadowEnd = mesh.size();
    drawSpecials(mesh, s, match, camera);
    for (auto& shot : combat.shots)
        drawTrail(mesh, shot.trail);
    for (auto& shot : combat.fading)
        drawTrail(mesh, shot.trail);
    for (auto& driver : match.drivers) {
        if (s.effectSprites[6].empty() || !driver.vitals.alive() || driver.gunDelay < 7)
            continue;
        auto last = driver.rightSide ? Mount::Left : Mount::Right;
        auto muzzle = mountPosition(s.models[driver.model], driver, last);
        auto half = s.effectSizes[6] * .125f;
        quad(mesh, muzzle, right * half.x, up * half.y, vec3(.5f), s.effectSprites[6].front());
    }
    for (auto& part : combat.particles) {
        auto& seq = s.effects[part.sequence];
        if (seq.empty())
            continue;
        auto frame = seq[seq.size() * part.age / part.duration];
        float size = part.size * .5f;
        auto tint = vec3(part.sequence == 2 || part.sequence == 5 ? .5f : 1.f);
        quad(mesh, part.position, right * size, up * size, tint, frame);
    }
    if (!s.effects[4].empty()) {
        for (auto& node : combat.arcs) {
            float a = (node.age / 2) * glm::radians(-22.5f);
            auto x = right * std::cos(a) + up * std::sin(a), y = up * std::cos(a) - right * std::sin(a);
            quad(mesh, node.position, x * 80.f, y * 80.f, vec3(1),
                 s.effects[4][node.age / 6 % s.effects[4].size()]);
        }
    }
    for (auto& part : combat.streams) {
        bool flame = part.kind == Effect::Flame;
        auto& seq = flame ? s.effects[0] : s.effectSprites[2];
        if (seq.empty())
            continue;
        auto frame = seq[part.frame];
        auto half = part.width() * .5f;
        if (flame) {
            for (auto at : {part.position, part.midpoint()})
                quad(mesh, at, right * half, up * half, vec3(.5f), frame);
        } else {
            auto side = glm::cross(part.forward, part.up);
            auto tint = vec3((64 - 4 * part.age) / 128.f);
            quad(mesh, part.midpoint(), side * half, part.up * 20.f, tint, frame);
        }
    }
    auto& flames = s.effects[3];
    if (!flames.empty()) {
        for (auto& shot : combat.shots) {
            if (shot.variant != -5 && shot.variant != 3 && shot.variant != 4)
                continue;
            auto dir = unit(shot.velocity, vec3(0, -1, 0));
            auto side = unit(glm::cross(dir, vec3(0, 1, 0)), right);
            auto tint = shot.variant == 3 ? vec3(0, 0, 1.25f) : vec3(1);
            if (!s.effectSprites[0].empty())
                quad(mesh, shot.position, right * (s.effectSizes[0].x * .5f),
                     up * (s.effectSizes[0].y * .5f), tint, s.effectSprites[0].front());
            int age = shot.variant == -5 ? std::max(0, shot.age - 2) : shot.age;
            auto frame = flames[shot.variant == 3 ? 0 : age / 4 % flames.size()];
            quad(mesh, shot.position - dir * 200.f, side * 70.f, -dir * 200.f, tint, frame);
            if (shot.variant != -5)
                quad(mesh, shot.position - dir * 200.f, glm::cross(side, dir) * 70.f, -dir * 200.f, tint,
                     frame);
        }
        auto flame = [&](vec3 at, float width, float height, unsigned age) {
            quad(mesh, at + vec3(0, height * .5f, 0), right * (width * .5f), up * (height * .5f),
                 vec3(.375f), flames[age / 4 % flames.size()]);
        };
        for (auto& fire : combat.fires)
            flame(fire.position, fire.width, fire.width * 1.5f, fire.age);
        for (auto& d : match.drivers)
            if (d.vitals.alive() && d.burning)
                flame(d.position + d.up * 64.f, 120, 120, combat.tick);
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
    return {opaque, shadowEnd};
}
} // namespace tm3
