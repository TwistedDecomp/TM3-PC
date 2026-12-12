#pragma once
#include "game/battle/combat.hpp"
#include "game/camera.hpp"
namespace tm3 {
size_t buildEffects(Mesh&, const Scene&, const Combat&, const Camera&);
}
