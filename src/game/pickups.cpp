#include "game/pickups.hpp"
#include <algorithm>
#include <numbers>

namespace tm3 {
Pickups::Pickups(const Scene& scene) {
    for (auto& spawn : scene.pickupSpawns)
        states.push_back({spawn, spawn.entry >= 0 ? -1 : 0});
}

void Pickups::release(int entry) {
    for (auto& item : states)
        if (item.entry == entry)
            item.remaining = 0;
}
void Pickups::advance() {
    constexpr float turn = 2 * std::numbers::pi_v<float>;
    for (auto& item : states) {
        if (item.remaining > 0)
            --item.remaining;
        if (item.remaining)
            continue;
        item.angle += turn * 100 / 4096;
        if (item.angle >= turn)
            item.angle -= turn;
    }
}

bool Pickups::collect(const Scene& scene, Driver& driver, int roster, int active) {
    if (!driver.vitals.alive())
        return false;
    bool collected = false;
    for (auto& item : states) {
        if (item.remaining != 0)
            continue;
        if (!driver.touches(scene, item.position, 40))
            continue;
        int ticks = item.respawnTicks;
        if (item.health()) {
            driver.vitals.heal(item.amount);
            if (ticks >= 0)
                ticks = ticks * roster / std::max(1, active);
        } else if (item.kind == 14)
            driver.transmission.energy = Transmission::capacity;
        else if (!driver.model && !driver.inventory.collect(item.kind, item.amount))
            continue;
        item.remaining = ticks < 0 ? -1 : 2 * (ticks + 1) + 1;
        collected = true;
    }
    return collected;
}
} // namespace tm3
