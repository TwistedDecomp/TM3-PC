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

void Pursuit::chooseAction(const Scene& s, Driver& car, std::span<const Driver> drivers,
                           const Combat& combat, Controls& controls) {
    const auto& spec = s.models[car.model].vehicle;
    int region = regionAt(s.navigation, car.position.y);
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

    // The original checks armed items before the normal action timer.
    for (const auto& shot : combat.shots) {
        if (shot.owner != int(car.model) || !shot.detonable())
            continue;
        auto trigger = spec.proximity[shot.slot == Remote ? 0 : shot.slot == Rain ? 1 : 2];
        if (distance2D(shot.position - car.position) <= trigger.distance)
            continue;
        bool timeout = shot.slot == Remote && shot.age >= 150;
        int zone = shot.slot == Remote ? regionAt(s.navigation, shot.position.y) : region;
        for (const auto& d : drivers)
            if (timeout || (d.model != car.model && d.vitals.alive() &&
                            zone == regionAt(s.navigation, d.position.y) &&
                            distance2D(d.position - shot.position) < trigger.radius)) {
                car.inventory.selected = shot.slot;
                controls.secondary = true;
                return;
            }
    }
    if (actionDelay > 0 && --actionDelay)
        return;
    actionDelay = 2 * (spec.actionInterval + 1);
    if (!total)
        return;
    if (!random)
        random = unsigned(car.model);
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
        return;
    car.inventory.selected = slot;
    controls.target = nearest[group];
    controls.secondary = true;
    controls.lookBack = group >= 6 && slot != Remote;
}
} // namespace tm3
