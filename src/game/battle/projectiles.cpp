#include "game/battle/projectiles.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
namespace tm3 {
const Projectile& projectile(int variant) {
    // weapon_tables_init.c, projectile_definitions.c. Only active variants.
    static constexpr Projectile standard[] = {
        {6000, 300, 800, 1200, 400, 15, 1880, 0, 256, 10, {255, 255, 32}},
        {6000, 400, 2000, 1090, 200, 15, 1560, 0, 256, 10, {192, 0, 192}},
        {6000, 800, 0, 1780, 600, 15, 1180, 0, 384, 10, {0, 0, 240}},
        {4600, 200, 1000, 400, 200, 7, 1180, 0, 256, 10, {0, 0, 208}},
        {5466, 600, 100, 512, 300, 13, 2000, 2048, 256, 10, {255, 128, 32}, 0, false, 120},
        {5000, 400, 0, 0, 500, 15, 1180, 0, 256, 0, {}, 0, false, 0, 1800},
        {10000, 80, 140, 400, 164, 14, 1280, 0, 256, 8, {80, 0, 0}},
        {6000, 200, 0, 1024, 200, 15, 880, 1600, 512, 0, {}},
        {4363, 500, 800, 1240, 639, 22, 1180, 3320, 256, 18, {64, 64, 64}},
    };
    static constexpr Projectile special[] = {
        {5000, 130, 1600, 1300, 100, 15, 1200, 0, 256, 10, {180, 180, 180}, 90},
        {5000, 400, 2400, 1000, 100, 15, 1200, 0, 256, 10, {0, 120, 0}, 180, true},
        {5000, 200, 800, 3222, 200, 15, 1200, 0, 256, 0, {}},
        {5000, 700, 100, 2048, 1000, 0, 1880, 1760, 256, 10, {0, 120, 0}},
        {5000, 1000, 0, 3700, 200, 15, 1400, 0, 256, 0, {}},
        {4096, 600, 1024, 1400, 196, 15, 1080, 0, 256, 10, {120, 0, 0}, 120},
        {5000, 300, 2000, 1200, 100, 15, 1280, 0, 512, 10, {0, 0, 200}, 160, true, 73, 100},
        {4000, 340, 2000, 2048, 100, -1, 1280, 512, 512, 0, {}, 160, true, 60, 100},
        {5000, 600, 2000, 1024, 100, 15, 1080, 0, 512, 12, {120, 0, 0}, 160, false, 60, 100},
        {6000, 340, 2000, 3222, 100, 0, 1280, 512, 512, 0, {}, 180, true, 60, 100}};
    if (variant >= 0 && variant <= 8)
        return standard[variant];
    if (variant >= 14 && variant <= 23)
        return special[variant - 14];
    throw std::logic_error("Unknown projectile variant");
}

void launch(Combat& combat, const Scene& scene, Driver& d, int slot, int variant, int target, bool rear,
            Mount mount, int height) {
    auto& car = scene.models[d.model];
    VehicleFrame aim(d);
    // fireQuadVolleySpecial rotates and shifts the raised Freeze offset
    // independently of the center mount, even for a rear volley.
    auto mountLocal = consoleVector(car.mounts[size_t(mount)]);
    auto start = worldVector(aim.world(mountLocal) + aim.rotate({0, -height, 0}));
    auto forward = rear ? -aim.forward : aim.forward;
    auto& def = projectile(variant);
    auto direction = normalizeQ12(forward + aim.rotate({0, -def.rise, 0}));
    auto axis = worldVector(direction) / 4096.f;
    auto tint = def.tint / 255.f;
    if (variant == 14 && mount != Mount::Center)
        tint = mount == Mount::Left ? vec3(1, 0, 0) : vec3(0, 0, 1);
    int duration = def.lifetime ? 2 * (def.lifetime + 1) : std::numeric_limits<int>::max();
    if (variant == 7 || variant == 16)
        target = -1;
    // The GTE consumes the low signed half of the launch speed, including
    // zero or negative relative speed when firing behind a fast vehicle.
    auto speed = uint16_t(def.speed + projectedSpeed(d, direction));
    auto velocity = worldVector(scaleQ12(direction, int16_t(speed)));
    auto& shot =
        combat.shots.emplace_back(Shot{start, velocity, tint, int(d.model), target, slot, 0, duration,
                                       def.damage, def.turn, float(def.impulse), variant});
    shot.speed = speed;
    shot.frame.face(direction);
    shot.contactCenter = shot.position;
    if (def.trailWidth) {
        shot.trail.width = def.trailWidth;
        shot.trail.count = variant == 6 ? 4 : 8;
        shot.trail.index = shot.trail.count - 1;
        shot.trail.colorStep = glm::ivec3(glm::round(tint * 255.f)) / shot.trail.count;
        shot.trail.points.fill({start, start, start});
    }
    if (!rear) {
        auto recoil = -axis * float(def.recoil);
        d.impulseFeedback(recoil);
        d.pendingImpulse += recoil;
    }
    if (def.sample >= 0) {
        shot.voice = combat.nextVoice++;
        int volume = variant == 2 || variant == 8 || variant == 19 ? 160 : 128;
        combat.sounds.push_back(
            {def.sample, def.pitch, start, shot.voice, volume, SoundKind::Projectile});
    }
}
void launchSpecial(Combat& combat, const Scene& s, Driver& d, int target, bool rear) {
    auto& name = s.models[d.model].name;
    auto fire = [&](int variant, Mount mount = Mount::Center) {
        launch(combat, s, d, variant == 3 ? Freeze : Special, variant, target, rear, mount);
    };
    if (name == "WARTHOG") {
        fire(14);
        fire(14, Mount::Left);
        fire(14, Mount::Right);
    } else if (name == "MINION" || name == "PRIMEVAL") {
        bool minion = name == "MINION";
        // fireQuadVolleySpecial rotates the offset with the car. Only the
        // Freeze shot uses it. Primeval uses the three unmodified mounts.
        if (minion)
            launch(combat, s, d, Freeze, 3, target, rear, Mount::Center, 200);
        fire(minion ? 19 : 22);
        fire(minion ? 20 : 22, Mount::Left);
        fire(minion ? 20 : 23, Mount::Right);
    } else if (name == "SPECTRE")
        fire(15);
    else if (name == "SWEET")
        fire(16);
    else if (name == "RDKILL")
        fire(17);
    else if (name == "GRIMM")
        fire(18);
    else if (name == "FPOWER")
        fire(21);
    else if (name == "DARKSIDE")
        fire(3);
}
} // namespace tm3
