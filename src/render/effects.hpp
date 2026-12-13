#pragma once
#include "game/battle/match.hpp"
#include "game/camera.hpp"
namespace tm3 {
struct EffectRanges {
    size_t opaqueEnd, shadowEnd, billboardStart;
};
EffectRanges buildEffects(Mesh&, const Scene&, const Match&, const Camera&);
}
