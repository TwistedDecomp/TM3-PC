#pragma once
#include "game/battle/commands.hpp"
#include "game/drive.hpp"
#include <optional>
#include <span>
namespace tm3 {
std::vector<int> findRoute(const Navigation&, int from, int to);
struct Combat;
int regionAt(const Navigation&, float height);
struct Pursuit {
    std::vector<int> route;
    int search = 0, stalled = 0, reverse = 0, turbo = 0, lastTrigger = -1;
    int actionDelay = 0, jumpDelay = -1, invisibleDelay = -1;
    int remoteDelay = -1, remoteRegion = 0;
    vec3 remotePosition{};
    bool primaryHeld = false;
    std::optional<int> pendingTarget;
    unsigned random = 0;
    Command combatInput(const Scene&, Driver&, std::span<const Driver>, const Combat&, Controls&);
    Command chooseAction(const Scene&, Driver&, std::span<const Driver>, const Combat&, Controls&);
    int roll();
    Controls update(const Scene&, Driver&, const Driver&);
};
} // namespace tm3
