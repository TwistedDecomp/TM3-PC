#pragma once
#include "game/battle/specials.hpp"
namespace tm3 {
bool contactAttack(const Scene&, Driver& attacker, Driver& other, std::span<SpecialEffect>);
void advanceContactAttacks(std::span<Driver>, std::span<SpecialEffect>);
} // namespace tm3
