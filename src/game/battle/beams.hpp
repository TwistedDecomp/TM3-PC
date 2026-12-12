#pragma once
#include "game/drive.hpp"
#include <span>
namespace tm3 {
struct Combat;
struct MapBeam {
    vec3 start, end, step, left, right;
    int owner;
    unsigned voice;
    int age = 0;
};
void launchBeam(Combat&, const Scene&, int owner, const vec3* marker);
void advanceBeams(Combat&, Scene&, std::span<Driver>);
} // namespace tm3
