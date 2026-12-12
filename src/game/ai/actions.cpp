#include "game/ai/pursuit.hpp"
#include "game/battle/combat.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace tm3 {
int regionAt(const Navigation& nav, float height) {
    for (size_t i = 0; i < nav.regions.size(); ++i)
        if (height > nav.regions[i].bottom && height <= nav.regions[i].top)
            return int(i);
    return 0;
}

int Pursuit::roll() {
    random = random * 0x41c64e6du + 0x3039u;
    return (random >> 16) & 32767;
}

namespace {
int distance2D(vec3 delta) {
    int x = std::abs(int(delta.x)), z = std::abs(int(delta.z));
    return x + z - std::min(x, z) / 2;
}

int groupFor(const DriveSettings& spec, float angle, float distance) {
    int bearing = std::abs(angle) * 4096 / std::numbers::pi_v<float>;
    auto& limits = spec.targetAngles;
    auto& ranges = spec.targetDistances;
    int band = distance < ranges[0] ? 0 : distance < ranges[1] ? 1 : distance < ranges[2] ? 2 : -1;
    int sector = bearing < limits[0]   ? 0
                 : bearing < limits[1] ? 3
                 : bearing > limits[2] ? 6
                 : bearing > limits[3] ? 9
                                       : -1;
    return sector < 0 || band < 0 ? -1 : sector + band;
}
} // namespace

// updateActorControls rotates through four phases at 30 Hz. Machine guns
// stay held between decisions, while commands and new shots are pulses.
Command Pursuit::combatInput(const Scene& s, Driver& car, std::span<const Driver> drivers,
                             const Combat& combat, Controls& controls) {
    auto frame = combat.tick - 1;
    Command command = Command::None;
    if (frame % 8 == 2 * (car.model % 4)) {
        command = chooseAction(s, car, drivers, combat, controls);
        primaryHeld = controls.primary;
        if (car.turboDelay >= 0 && car.turboDelay-- == 0)
            turbo = 4 * 8;
    }
    controls.primary = primaryHeld;
    if (turbo > 0) {
        controls.turbo = true;
        --turbo;
    }
    if (car.frozen) {
        primaryHeld = false;
        pendingTarget.reset();
        return Command::None;
    }
    // updateSelectedWeapon leaves the CPU request set until its slot
    // becomes ready. A rear action uses its separate command path.
    if (controls.secondary)
        pendingTarget.reset();
    if (pendingTarget) {
        controls.secondary = true;
        controls.target = *pendingTarget;
    }
    if (controls.secondary && !controls.lookBack && car.inventory.cooldown() > 0 &&
        !combat.active(car.model, car.inventory.selected))
        pendingTarget = controls.target;
    else
        pendingTarget.reset();
    return command;
}

Command Pursuit::chooseAction(const Scene& s, Driver& car, std::span<const Driver> drivers,
                              const Combat& combat, Controls& controls) {
    const auto& spec = s.models[car.model].vehicle;
    int region = regionAt(s.navigation, car.position.y);
    if (!random) {
        random = unsigned(car.model);
        jumpDelay = roll() % 225;
        invisibleDelay = 225 + roll() % 675;
    }
    auto forward = car.forward();
    auto right = glm::cross(forward, vec3(0, 1, 0));
    std::array<int, 12> nearest;
    nearest.fill(-1);
    std::array<float, 12> ranges{};
    int total = 0;
    for (size_t i = 0; i < drivers.size(); ++i) {
        auto& d = drivers[i];
        if (i == car.model || d.invisible || !d.vitals.alive() ||
            regionAt(s.navigation, d.position.y) != region)
            continue;
        // actor_target_list.c excludes computer drivers below 30 percent health.
        if (i && d.vitals.health * 4096 / d.vitals.maximum < 1229)
            continue;
        auto delta = d.position - car.position;
        delta.y = 0;
        constexpr vec3 lift{0, 80, 0};
        if (distance2D(delta) >= spec.targetRadius ||
            trace(s, car.position + lift, d.position + lift).found)
            continue;
        float angle = std::atan2(glm::dot(right, delta), glm::dot(forward, delta));
        float distance = glm::length(delta);
        int group = groupFor(spec, angle, distance);
        if (group < 0)
            continue;
        if (nearest[group] < 0 || distance < ranges[group]) {
            nearest[group] = int(i);
            ranges[group] = distance;
        }
        total += spec.weights[group];
    }
    controls.primary = nearest[0] >= 0 || nearest[1] >= 0;

    // On normal difficulty only narrow front and rear contacts count
    // toward these timers. Jump takes priority over invisibility.
    if (controls.primary || nearest[2] >= 0 || nearest[6] >= 0 || nearest[7] >= 0 || nearest[8] >= 0) {
        if (--jumpDelay < 0) {
            jumpDelay = roll() % 225;
            return Command::Jump;
        }
        if (--invisibleDelay < 0) {
            invisibleDelay = 225 + roll() % 675;
            return Command::Invisible;
        }
    }
    // Remote keeps the position and region of the driver when deployed.
    // Rain and Sweet Tooth use the moving projectile in the driver's region.
    for (int slot : {Remote, Rain, Special}) {
        auto it = std::find_if(combat.shots.begin(), combat.shots.end(), [&](auto& shot) {
            return shot.owner == int(car.model) && shot.slot == slot && shot.detonable();
        });
        if (it == combat.shots.end()) {
            if (slot == Remote)
                remoteDelay = -1;
            continue;
        }
        bool bomb = slot == Remote;
        if (bomb && remoteDelay < 0)
            continue;
        bool timeout = bomb && remoteDelay == 0;
        if (bomb && remoteDelay > 0)
            --remoteDelay;
        auto trigger = spec.proximity[bomb ? 0 : slot == Rain ? 1 : 2];
        auto position = bomb ? remotePosition : it->position;
        if (distance2D(position - car.position) <= trigger.distance)
            continue;
        int zone = bomb ? remoteRegion : region;
        bool nearby = std::any_of(drivers.begin(), drivers.end(), [&](auto& d) {
            return d.model != car.model && d.vitals.alive() &&
                   zone == regionAt(s.navigation, d.position.y) &&
                   distance2D(d.position - position) <= trigger.radius;
        });
        if (timeout || nearby) {
            if (bomb)
                remoteDelay = -1;
            car.inventory.selected = slot;
            controls.secondary = true;
            return Command::None;
        }
    }
    if (--actionDelay >= 0)
        return Command::None;
    actionDelay = drivers.front().vitals.alive() ? spec.actionInterval : spec.alternateActionInterval;
    if (!total)
        return Command::None;
    // Each target contributes to the roll, but each eligible row is scanned once.
    int value = roll() % total;
    int group = 0;
    for (int i = 11; i >= 0; --i) {
        if (nearest[i] >= 0 && (value -= spec.weights[i]) <= 0) {
            group = i;
            break;
        }
    }
    int choice = roll() % 100;
    int slot = Fire;
    for (int i = SlotCount - 1; i >= 0; --i) {
        if ((choice -= spec.actions[group][i]) <= 0) {
            slot = i == 6 ? Napalm : i;
            break;
        }
    }
    if ((slot > Mortar && slot != Special) || combat.active(car.model, slot))
        return Command::None;
    if (slot == Remote) {
        remoteDelay = 75;
        remotePosition = car.position;
        remoteRegion = region;
    }
    car.inventory.selected = slot;
    controls.target = nearest[group];
    controls.secondary = true;
    controls.lookBack = group >= 6 && slot != Remote;
    return Command::None;
}
} // namespace tm3
