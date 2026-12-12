#pragma once
#include "game/battle/combat.hpp"
namespace tm3 {
void drawProjectileShadow(Mesh&, const Scene&, const Shot&);
void drawProjectile(Mesh&, const Scene&, const Shot&);
void drawTrail(Mesh&, const Trail&);
} // namespace tm3
