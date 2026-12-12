#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
namespace tm3 {
// A second press and the AI proximity test both use the last completed
// 30 Hz endpoint. A head with a pending contact is already at that point.
vec3 Shot::triggerPosition() const {
    if ((variant == 7 || variant == 16) && (age & 1) && !pending())
        return position - bulletStep(velocity);
    return position;
}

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
        vec3 p = shot.variant == 16 ? shot.contactCenter : shot.position;
        if (shot.slot == Rain) {
            spawnParticle(s, p, 512, 0);
            sounds.push_back({0, 1000, p});
            // spawnProjectileFan uses the forward projection and a truncated
            // angle step of 682 in a 4096-unit turn. PSX +Z maps to PC -Z.
            auto forward = shot.frame.forward;
            int projection = dotQ12(consoleVector(shot.velocity), forward);
            auto base = scaleQ12(forward, projection / 8);
            for (int i = 1; i <= 6; i++) {
                auto radial = cosSinQ12(i * (4096 / 6)) * 768;
                vec3 v = worldVector(base + glm::ivec3(roundQ12(radial.x), -1536, roundQ12(radial.y)));
                fan.push_back({p, v, {1, 1, 1}, shot.owner, -1, Rain, 0, 240, 0, 0, 0, -5});
                fan.back().frame.face(normalizeQ12(consoleVector(v)));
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
            if (remote)
                castGroundRays(s, p);
        }
    }
    std::erase_if(shots, [](auto& shot) { return shot.age >= shot.duration; });
    shots.insert(shots.end(), fan.begin(), fan.end());
}
} // namespace tm3
