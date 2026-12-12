#pragma once
#include "game/battle/commands.hpp"
#include "game/drive.hpp"
#include <span>
namespace tm3 {
std::vector<int> findRoute(const Navigation&, int from, int to);
struct Combat;
int nearestNode(const Scene&, vec3);
bool visibleContact(const Scene&, const Driver&, const Driver&);
int regionAt(const Navigation&, float height);
bool navigationBlocked(const Region&, glm::vec2 from, glm::vec2 to);
struct Pursuit {
    std::vector<int> route;
    int search = 0, stalled = 0, reverse = 0, turbo = 0, lastTrigger = -1;
    int actionDelay = 0, jumpDelay = -1, invisibleDelay = -1;
    int remoteDelay = -1, remoteRegion = 0;
    vec3 remotePosition{};
    bool primaryHeld = false;
    bool pendingShot = false, timedRoam = false;
    int opponent = -1, pathDelay = -1;
    int playerDamage = 0;
    void setOpponent(int index);
    void beginRoute(const Scene&, const Driver&, std::vector<int> path);
    void reactToDamage(const Scene&, Driver&, std::span<const Driver>, std::span<const Pursuit>);
    void plan(const Scene&, const Driver&, std::span<const Driver>, std::span<const Pursuit>);
    std::vector<int> roam(const Navigation&, int start, int length);
    unsigned random = 0;
    Command drive(const Scene&, Driver&, std::span<const Driver>, std::span<const Pursuit>,
                  const Combat&, Controls&);
    Command combatInput(const Scene&, Driver&, std::span<const Driver>, const Combat&, Controls&);
    Command chooseAction(const Scene&, Driver&, std::span<const Driver>, const Combat&, Controls&);
    bool decisionFrame(const Driver&, const Combat&) const;
    int roll();
    Controls update(const Scene&, Driver&, std::span<const Driver>);
};
} // namespace tm3
