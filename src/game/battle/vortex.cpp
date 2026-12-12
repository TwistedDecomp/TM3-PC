#include "game/battle/vortex.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace tm3 {
void startVortex(Combat& combat, const Scene& scene, const Driver& d) {
    auto origin = consoleVector(d.bodyOrigin());
    auto p = worldVector(origin);
    // The PC origin can sit one suspension stroke below the road.
    float ground = groundHeight(scene, p + vec3(0, 12, 0));
    if (ground > -16384)
        p.y = ground;
    auto id = combat.nextVoice++;
    combat.vortices.push_back({p, int(d.model), id, origin.y});
    combat.sounds.push_back({4, 1200, p, id, 255});
}
void updateVortices(Combat& combat, const Scene& s, std::span<Driver> cars) {
    std::erase_if(combat.vortices, [&](Vortex& vortex) {
        if (++vortex.age & 1)
            return false;
        int age = vortex.age / 2;
        if (age == 181) {
            auto p = vortex.position;
            combat.sounds.push_back({4, 0, p, vortex.voice});
            auto& ring = combat.specials.emplace_back(SpecialEffect{
                Effect::Blast, vortex.owner, p + vec3(0, 100, 0), 30, 0, 0, -1, 384, 2048, 800});
            ring.color = {0, 0, 64};
            ring.height = 48;
            combat.burstAndTriangles(s, p + vec3(0, 200, 0));
            return true;
        }
        // updateGroundAreaEffect uses the previous yaw and scale when
        // composing the matrix. Rotation speed accumulates in Q12.
        if (vortex.angularSpeed < 0x200000)
            vortex.angularSpeed += 0x4000;
        vortex.yaw = vortex.angle * (2 * std::numbers::pi_v<float> / 4096);
        vortex.angle = (vortex.angle + ((vortex.angularSpeed + 2048) >> 12)) & 4095;
        vortex.scale = (512 + (age - 1) * 128) / 4096.f;
        auto component = [](float a) {
            return ((int(std::round(std::abs(a) * 4096)) - 1) / 16) / 128.f;
        };
        vortex.color = {0, component(std::cos(vortex.yaw)), component(std::sin(vortex.yaw))};
        combat.sounds.push_back({4, 1200 + 40 * age, vortex.position, vortex.voice, 255});
        auto center = consoleVector(vortex.position);
        for (auto& d : cars) {
            if (!d.vitals.alive() || int(d.model) == vortex.owner)
                continue;
            auto pivot = consoleVector(d.pivot(s));
            if (!areaOverlap(s, center, 2048, pivot, d.collisionRadius(s), vortex.cornerY))
                continue;
            auto& car = s.models[d.model];
            auto delta = center - pivot;
            auto dir = worldVector(normalizeQ12(delta)) / 4096.f;
            int strength = 0x1f00 / std::max(1, vectorLength(delta)) + 256;
            if (vortex.owner && d.model)
                strength -= strength / 4;
            // The terrain conversion reverses the Y and Z axes.
            vec3 side{dir.z, dir.y, -dir.x};
            contactImpulse(car, d, dir * float(strength) + side * float(strength / 4));
        }
        return false;
    });
}
} // namespace tm3
