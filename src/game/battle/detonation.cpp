#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include <algorithm>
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
        if (shot.slot == Eye)
            continue;
        vec3 p = shot.position;
        if (shot.slot == Rain) {
            spawnParticle(s, p, 512, 0);
            sounds.push_back({0, 1000, p});
            // spawnProjectileFan uses the forward projection and a truncated
            // angle step of 682 in a 4096-unit turn. PSX +Z maps to PC -Z.
            auto forward = consoleVector(shot.heading * 4096.f);
            int projection = dotQ12(consoleVector(shot.velocity), forward);
            auto base = scaleQ12(forward, projection / 8);
            for (int i = 1; i <= 6; i++) {
                auto radial = cosSinQ12(i * (4096 / 6)) * 768;
                vec3 v = worldVector(base + glm::ivec3(roundQ12(radial.x), -1536, roundQ12(radial.y)));
                fan.push_back({p, v, {1, 1, 1}, shot.owner, -1, Rain, 0, 240, 0, 0, 0, -5});
            }
        } else {
            bool remote = shot.slot == Remote;
            specials.push_back({Effect::Blast, shot.owner, p + vec3(0, remote ? 32 : 0, 0), 40, 0, 0, -1,
                                384, 2048, remote ? 1940 : 2000});
            auto& ring = specials.back();
            ring.texture = remote ? 5 : 0;
            ring.height = 80;
            ring.radiusScale = remote ? 0x555 : 0x400;
            ring.color = remote ? vec3(128) : vec3(96, 64, 16);
            burstAndTriangles(s, p + vec3(0, remote ? 0 : 200, 0));
            if (remote) {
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
