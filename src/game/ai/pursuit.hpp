#pragma once
#include "game/drive.hpp"
namespace tm3 {
std::vector<int> findRoute(const Navigation&, int from, int to);
struct Pursuit {
    std::vector<int> route;
    int search = 0, stalled = 0, reverse = 0, turbo = 0, lastTrigger = -1;
    Controls update(const Scene&, const Driver&, const Driver&);
};
} // namespace tm3
