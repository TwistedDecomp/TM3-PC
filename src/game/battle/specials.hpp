#pragma once
#include "game/drive.hpp"
#include <span>
namespace tm3 {
struct Combat;
enum class Effect { Drill, Ring, Blast, Vortex, Flame, Lunge, Arc, Wave };
struct SpecialEffect {
    Effect kind;
    int owner;
    vec3 position;
    int duration;
    int age = 0;
    unsigned touched = 0;
    int captured = -1;
};
void beginSpecial(Combat&, const CarModel&, Driver&, int owner, bool rear);
void updateSpecials(Combat&, const Scene&, std::span<Driver>);
} // namespace tm3
