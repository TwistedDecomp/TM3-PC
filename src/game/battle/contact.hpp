#pragma once
#include "game/battle/specials.hpp"
namespace tm3 {
int distance3D(vec3);
bool contactAttack(const Scene&, Driver& attacker, Driver& other, std::span<SpecialEffect>);
void advanceContactAttacks(const Scene&, std::span<Driver>, std::span<SpecialEffect>);
} // namespace tm3
