#include "render/effects.hpp"
#include "render/projectiles.hpp"
#include "render/specials.hpp"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
namespace tm3 {
namespace {
void quad(Mesh& mesh, vec3 center, vec3 x, vec3 y, vec3 tint, const QuadTexture& tex) {
    for (int k : {0, 1, 2, 1, 3, 2})
        mesh.push_back({center + (k & 1 ? x : -x) + (k & 2 ? -y : y), tex.uv[k], tint, tex.texture});
}

// drawMapSprite keeps the base on the ground and turns only the horizontal
// axis toward the camera. Its opaque packet is biased by 24 depth buckets.
void drawSpray(Mesh& mesh, const Scene& s, const WheelSpray& spray, const Camera& camera, vec3 right) {
    if (!spray.visible)
        return;
    float depth = glm::dot(spray.position - camera.eye, camera.forward);
    if (depth <= 0)
        return;
    float biased = std::max(9.f, 4.f * (std::floor(depth / 4) - 24));
    auto axis = normalizeQ12(consoleVector(vec3(right.x, 0, right.z) * 4096.f));
    auto edge = worldVector(scaleQ12(axis, spray.width / 32));
    vec3 top(0, spray.height / 16, 0);
    const auto& frame = s.wheelSprites[spray.material].frames[spray.frame];
    for (int k : {0, 1, 2, 1, 3, 2}) {
        auto p = spray.position + (k & 1 ? edge : -edge);
        if (!(k & 2))
            p += top;
        p = camera.eye + (p - camera.eye) * (biased / depth);
        mesh.push_back({p, frame.uv[k ^ int(spray.flip)], vec3(spray.shade / 128.f), frame.texture});
    }
}

// vehicle_draw.c submits a forward-facing flash in the vehicle's bucket.
// The car then draws first. A flash pointing away goes behind the car,
// where normal depth testing against the body handles the occlusion.
void drawMuzzle(Mesh& mesh, const Scene& s, const Driver& driver, const Camera& camera, vec3 right,
                vec3 up) {
    if (s.effectSprites[6].empty() || !driver.vitals.alive() || !driver.muzzleFlash ||
        (!driver.model && camera.view == View::InCar) ||
        (driver.model && driver.invisible && !driver.frozen))
        return;
    float bodyDepth = glm::dot(driver.bodyOrigin() - camera.eye, camera.forward);
    auto delta = *driver.muzzleFlash - camera.eye;
    float depth = glm::dot(delta, camera.forward);
    if (bodyDepth <= 0 || depth < 36)
        return;
    auto half = glm::ivec2(s.effectSizes[6]) / 8;
    float scale = 1;
    if (glm::dot(driver.aimAxis(), camera.forward) <= 0) {
        // Shift along the view ray and rescale the quad to retain its
        // projected position and size, even when the mount is inside the CAR.
        float biased = std::max(9.f, 16.f * std::floor(bodyDepth / 16) - 384.f);
        scale = biased / depth;
    }
    quad(mesh, camera.eye + delta * scale, right * (half.x * scale), up * (half.y * scale), vec3(.5f),
         s.effectSprites[6].front());
}

bool flameShot(const Shot& shot) { return shot.variant == -5 || shot.variant == 3 || shot.variant == 4; }

vec3 flameTint(const Shot& shot) { return shot.variant == 3 ? vec3(0, 0, 1.25f) : vec3(1); }

// drawTravelingQuad uses the saved matrix and a 64-bucket bias. Shift
// the quad along its viewing rays without changing its projected size.
void drawWave(Mesh& mesh, const Scene& s, const StreamSegment& part, const Camera& camera) {
    if (part.flame() || !part.registered(s) || s.effectSprites[2].empty())
        return;
    float depth = glm::dot(worldVector(part.center) - camera.eye, camera.forward);
    int bucket = int(depth / 4);
    if (bucket < 9)
        return;
    float scale = std::max(9, 4 * (bucket - 64)) / depth;
    auto tint = vec3((64 - 4 * part.age) / 128.f);
    const auto& tex = s.effectSprites[2][part.frame];
    int x = part.width() / 2;
    for (int k : {0, 1, 2, 1, 3, 2}) {
        auto local = part.basis.rotate({k & 1 ? x : -x, k & 2 ? 20 : -20, 0});
        auto point = worldVector(part.center + local);
        mesh.push_back({camera.eye + (point - camera.eye) * scale, tex.uv[k], tint, tex.texture});
    }
}

// drawBillboardQuad supplies a common depth bias for this batch.
void drawBillboards(Mesh& mesh, const Scene& s, const Match& match, vec3 right, vec3 up) {
    const auto& combat = match.combat;
    for (auto& part : combat.particles) {
        auto& seq = s.effects[part.sequence];
        if (seq.empty() || !part.visible())
            continue;
        // prepareBillboard truncates both half extents. burstColors uses
        // 0x80 as neutral modulation, with 0xff for bright bursts.
        float half = part.size / 2;
        auto tint = vec3((part.sequence == 2 || part.sequence == 5 ? 64 : 255) / 128.f);
        quad(mesh, part.position, right * half, up * half, tint, seq[part.frame(seq.size())]);
    }
    if (!s.effects[0].empty())
        for (auto& part : combat.streams) {
            if (!part.flame() || !part.registered(s))
                continue;
            auto half = part.width() * .5f;
            for (auto at : {worldVector(part.center), worldVector(part.position)})
                quad(mesh, at, right * half, up * half, vec3(.5f), s.effects[0][part.frame]);
        }
    if (!s.effectSprites[0].empty()) {
        auto half = glm::ivec2(s.effectSizes[0]) / 2;
        for (const auto& shot : combat.shots)
            if (flameShot(shot))
                quad(mesh, shot.position, right * float(half.x), up * float(half.y), flameTint(shot),
                     s.effectSprites[0].front());
    }
    auto& flames = s.effects[3];
    if (!flames.empty()) {
        auto flame = [&](vec3 at, float width, float height, unsigned age) {
            quad(mesh, at + vec3(0, height * .5f, 0), right * (width * .5f), up * (height * .5f),
                 vec3(.375f), flames[(age - 1) / 2 % flames.size()]);
        };
        for (auto& fire : combat.fires)
            if (fire.age)
                flame(fire.position, fire.width, fire.width * 1.5f, fire.age);
        for (auto& d : match.drivers)
            if (d.vitals.alive() && d.burnTicks && d.burnAge)
                flame(d.pivot(s), 120, 120, d.burnAge);
    }
}
} // namespace

EffectRanges buildEffects(Mesh& mesh, const Scene& s, const Match& match, const Camera& camera) {
    const auto& combat = match.combat;
    mesh.clear();
    auto right = glm::normalize(glm::cross(camera.forward, camera.up));
    auto up = glm::cross(right, camera.forward);
    if (!s.radarDish.empty()) {
        auto rotation = combat.radarDish.worldBasis();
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
        drawBulletLine(mesh, shot, camera);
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
    for (const auto& spray : combat.sprays)
        drawSpray(mesh, s, spray, camera, right);
    size_t opaque = mesh.size();
    for (const auto& shot : combat.shots)
        drawProjectileShadow(mesh, s, shot);
    size_t shadowEnd = mesh.size();
    drawSpecials(mesh, s, match);
    // drawTumblingProjectileModel never draws the sampled ribbon.
    for (auto* group : {&combat.shots, &combat.fading})
        for (const auto& shot : *group)
            if (!shot.tumbling())
                drawTrail(mesh, shot.trail);
    for (const auto& driver : match.drivers)
        drawMuzzle(mesh, s, driver, camera, right, up);
    if (!s.effects[4].empty()) {
        for (auto& node : combat.arcs) {
            float a = (node.age / 2) * glm::radians(-22.5f);
            auto x = right * std::cos(a) + up * std::sin(a), y = up * std::cos(a) - right * std::sin(a);
            quad(mesh, node.position, x * 80.f, y * 80.f, vec3(1),
                 s.effects[4][node.age / 6 % s.effects[4].size()]);
        }
    }
    for (auto& light : s.billboards) {
        float phase = (combat.tick * light.phaseStep % 8192) * .00076699f;
        auto x = right * std::cos(phase) + up * std::sin(phase);
        auto y = up * std::cos(phase) - right * std::sin(phase);
        float intensity = light.blend == 3 ? .25f : 1.f;
        quad(mesh, light.position, x * (light.size.x * .5f), y * (light.size.y * .5f), vec3(intensity),
             light.sprite);
    }
    for (auto& part : combat.streams)
        drawWave(mesh, s, part, camera);
    for (const auto& shot : combat.shots)
        if (flameShot(shot))
            drawProjectileFlame(mesh, s, shot, flameTint(shot));

    size_t billboardStart = mesh.size();
    drawBillboards(mesh, s, match, right, up);
    return {opaque, shadowEnd, billboardStart};
}
} // namespace tm3
