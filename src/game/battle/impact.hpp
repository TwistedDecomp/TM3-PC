#pragma once
#include "game/battle/specials.hpp"
namespace tm3 {
bool resolveImpact(const Scene&, Driver&, Driver&, bool sustained,
                   std::span<SpecialEffect> effects = {});
}
