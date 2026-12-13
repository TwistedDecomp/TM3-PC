#pragma once
#include "game/battle/combat.hpp"
namespace tm3 {
struct Camera;
void drawBulletLine(Mesh&, const Shot&, const Camera&);
void drawProjectileShadow(Mesh&, const Scene&, const Shot&);
void drawProjectile(Mesh&, const Scene&, const Shot&);
void drawProjectileFlame(Mesh&, const Scene&, const Shot&, vec3 tint);
void drawTrail(Mesh&, const Trail&);
} // namespace tm3
