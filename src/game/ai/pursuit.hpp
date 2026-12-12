#pragma once
#include "game/drive.hpp"
#include <span>
namespace tm3 {
std::vector<int> findRoute(const Navigation&, int from, int to);
struct Combat;
int regionAt(const Navigation&, float height);
struct Pursuit {
    std::vector<int> route;
    int search = 0, stalled = 0, reverse = 0, turbo = 0, lastTrigger = -1;
    int actionDelay = 0;
    unsigned random = 0;
    void chooseAction(const Scene&, Driver&, std::span<const Driver>, const Combat&, Controls&);
    int roll();
    Controls update(const Scene&, Driver&, const Driver&);
};
} // namespace tm3
