#include "game/battle/combat.hpp"
#include "game/battle/projectiles.hpp"
#include <cmath>
namespace tm3 {
void Combat::impact(Scene& s, Shot& shot, Driver* victim, const Hit& hit) {
    auto p = shot.position;
    int kind = shot.variant;
    if (victim && kind != 16) {
        int damage = shot.damage;
        if (kind == 14)
            damage += int(std::round(130.f * ((shot.age - 1) / 2) / 60));
        victim->vitals.damage(damage);
    }
    if (kind < 0) {
        if (victim && kind == -3)
            victim->burning = 240;
        if (victim && kind == -4)
            victim->velocity += glm::normalize(shot.velocity) * shot.impulse;
        if (kind == -1) {
            spawnParticle(s, p, 60, 2);
            static constexpr int samples[]{6, -1, 24, 16, -1, -1, 6, 6, 6};
            int sample = samples[victim ? 0 : hit.surface];
            if (sample >= 0)
                sounds.push_back({sample, sample == 6 ? 2800 : 1400, p});
        } else
            bursts.push_back({p, 35});
        return;
    }
    if (shot.trail.count) {
        auto& tail = fading.emplace_back(shot);
        tail.duration = tail.age + 60;
    }
    auto& def = projectile(kind);
    if (kind == 3 && victim)
        victim->frozen = 180;
    if (kind == 4 && victim)
        victim->burning = 240;
    if (kind == 4 && !victim) {
        // spawnRadialBurst emits before updating its offset, so the first
        // two sprite effects share the impact point.
        for (int i = 0; i < 3; i++) {
            auto at = p + (i == 2 ? vec3(0, 0, 200) : vec3{});
            fires.push_back({at, 0, 480, 160});
            sounds.push_back({10, 1400, at});
        }
        spawnParticle(s, p, 768, 0);
        spawnParticle(s, p, 768, 1, {});
        specials.push_back(
            {Effect::Blast, shot.owner, p + vec3(0, 96, 0), 30, 0, 0, -1, 384, 1024, 700});
    } else if (kind == 8) {
        specials.push_back({Effect::Blast, shot.owner, p, 60, 0, 0, -1, 128, 764, 640});
        spawnParticle(s, p + vec3(0, 200, 0), 800, 0);
    } else if (kind == 17) {
        spawnParticle(s, p, 1024, 0);
        spawnParticle(s, p, 1024, 1);
        specials.push_back({Effect::Blast, shot.owner, p + vec3(0, 32, 0), 20, 0, 0, -1, 384, 760, 700});
        specials.back().texture = 0;
        specials.back().height = 80;
        specials.back().color = {48, 0, 0};
    } else {
        if (victim && kind != 3 && kind != 4) {
            auto impulse = shot.heading * shot.impulse + vec3(0, def.lift, 0);
            contactImpulse(s.models[victim->model], *victim, impulse);
        }
        if (kind == 7)
            return;
        spawnParticle(s, p, def.burst, 0);
    }
    sounds.push_back({0, 1000, p});
}
} // namespace tm3
