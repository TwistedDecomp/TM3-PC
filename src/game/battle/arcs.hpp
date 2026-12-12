#pragma once
#include "game/drive.hpp"
#include <span>
namespace tm3 {
struct Combat;
struct Ribbon {
    int target = -1;
    int age = 1, count = 0;
    std::array<vec3, 15> points{};
    vec3 edge{}, end{};
};
struct ArcNode {
    int owner;
    vec3 position;
    int range, lift, damage;
    int age = 0;
    unsigned voice = 0;
    glm::mat3 basis{1};
    std::vector<Ribbon> links{Ribbon{}};
};
void startArc(Combat&, const Scene&, const Driver&, int slot);
void advanceArcs(Combat&, const Scene&, std::span<Driver>);
} // namespace tm3
