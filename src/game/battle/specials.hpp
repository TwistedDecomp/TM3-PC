#pragma once
#include "game/drive.hpp"
#include <span>
namespace tm3 {
struct Combat;
enum class Effect { Drill, Ring, Blast, Flame, Lunge, Wave };
struct SpecialEffect {
    Effect kind;
    int owner;
    vec3 position;
    int duration;
    int age = 0;
    unsigned touched = 0;
    int captured = -1;
    int growth = 384, radial = 2048, lift = 1940;
    int radius = 0;
    bool affectsOwner = true, reverse = false;
    vec3 step{}, normal{0, 1, 0};
    int texture = -1, height = 32;
    vec3 color{32};
    int radiusScale = 0x400;
    vec3 right{1, 0, 0};
};
void beginSpecial(Combat&, const CarModel&, Driver&, int owner, bool rear);
void advanceRing(Combat&, const Scene&, std::span<Driver>, SpecialEffect&);
void updateSpecials(Combat&, const Scene&, std::span<Driver>);
} // namespace tm3
