#include "game/battle/combat.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace tm3 {
bool Combat::active(int owner, int slot) const {
    return std::any_of(shots.begin(), shots.end(), [&](auto& shot) {
        return shot.owner == owner && shot.slot == slot && shot.detonable();
    });
}

void Combat::detonate(Scene& s, std::span<Driver> drivers) {
    std::vector<Shot> fan;
    for (auto& shot : shots) {
        if (!shot.detonable() || shot.age < shot.duration)
            continue;
        auto& owner = drivers[shot.owner];
        auto& inv = owner.inventory;
        if (!shot.owner && owner.vitals.alive() && inv.ammo[shot.slot] > 0) {
            if (!--inv.ammo[shot.slot] && inv.selected == shot.slot)
                inv.cycle(1);
        }
        vec3 p = shot.position;
        if (shot.slot == Rain) {
            spawnParticle(s, p, 512, 0);
            sounds.push_back({0, 1000, p});
            // spawnProjectileFan uses the forward projection and a truncated
            // angle step of 682 in a 4096-unit turn. PSX +Z maps to PC -Z.
            auto forward = glm::normalize(shot.velocity);
            auto base = glm::round(forward * std::trunc(glm::dot(shot.velocity, forward) / 8));
            for (int i = 1; i <= 6; i++) {
                float a = (i * (4096 / 6)) * (2 * std::numbers::pi_v<float> / 4096);
                vec3 v = base + glm::round(vec3(std::cos(a) * 768, 1536, -std::sin(a) * 768));
                fan.push_back({p, v, {1, 1, 1}, shot.owner, -1, Rain, 0, 240, 0, 0, 0, -5});
            }
        } else {
            bool remote = shot.slot == Remote;
            specials.push_back({Effect::Blast, shot.owner, p + vec3(0, remote ? 32 : 0, 0), 40, 0, 0, -1,
                                384, 2048, remote ? 1940 : 2000});
            auto& ring = specials.back();
            ring.texture = 0;
            ring.height = 80;
            ring.color = {96, 64, 16};
            if (!remote)
                burstAndTriangles(s, p + vec3(0, 200, 0));
            else {
                spawnParticle(s, p, 1200, 0, {0, 700, 0});
                spawnParticle(s, p, 1200, 1, {});
                sounds.push_back({0, 1000, p});
                for (int i = 0; i < 8; i++) {
                    float a = i * std::numbers::pi_v<float> / 4;
                    for (int j = 1; j <= 5; j++) {
                        float elevation = (1024 - j * 409) * (2 * std::numbers::pi_v<float> / 4096);
                        auto dir =
                            vec3(std::cos(a), -std::sin(elevation), std::sin(a)) * std::cos(elevation);
                        auto ray = trace(s, p, p + dir * 2048.f);
                        if (ray.entry >= 0)
                            damageObject(s, ray.entry, 500, p + dir * (2048 * ray.fraction));
                    }
                }
            }
        }
    }
    std::erase_if(shots, [](auto& shot) { return shot.age >= shot.duration; });
    shots.insert(shots.end(), fan.begin(), fan.end());
}
} // namespace tm3
