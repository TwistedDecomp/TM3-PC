#pragma once
#include "game/battle/specials.hpp"
namespace tm3 {
// A single animated flame or traveling wave retains its launch transform.
struct StreamSegment {
    Effect kind;
    int owner;
    vec3 position, step, forward, up;
    int frame, age = 0;
    vec3 midpoint() const { return glm::trunc(position - step * .5f); }
    int width() const { return kind == Effect::Flame ? 80 + 8 * age : 100 + 32 * age; }
};
struct Combat;
void emitSegment(Combat&, const Scene&, const SpecialEffect&, const Driver&);
void updateStreams(Combat&, Scene&, std::span<Driver>);
} // namespace tm3
