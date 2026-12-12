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
            specials.push_back({Effect::Blast, shot.owner, p, 40});
            bursts.push_back({p, 360});
            sounds.push_back({21, 1500, p});
            if (shot.slot == Remote) {
                for (int i = 0; i < 8; i++) {
                    float a = i * std::numbers::pi_v<float> / 4;
                    for (int j = -2; j <= 2; j++) {
                        vec3 dir = glm::normalize(vec3(std::cos(a), j * .5f, std::sin(a)));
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
