#pragma once
#include "game/battle/sound.hpp"
#include "game/battle/specials.hpp"
#include <vector>
namespace tm3 {
bool resolveImpact(const Scene&, Driver&, Driver&, bool sustained, std::span<SpecialEffect> effects = {},
                   std::vector<SoundEvent>* sounds = nullptr);
}
