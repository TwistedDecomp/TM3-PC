#pragma once
#include "game/battle/specials.hpp"

namespace tm3 {
// The drawing matrix and direction belong to the segment, even when the
// emitter changes direction on the next tick. Positions use console axes.
struct StreamSegment {
    Effect kind;
    int owner;
    glm::ivec3 position{}, step{}, center{};
    RotationQ12 basis{};
    int frame = 0, age = 0;
    bool flame() const { return kind == Effect::Flame; }
    int damage() const { return flame() ? 4 : 16; }
    int width() const { return flame() ? 80 + 8 * age : 100 + 32 * age; }
    bool registered(const Scene& s) const { return age > 0 && !outsideMap(s, worldVector(center)); }
};
struct StreamEmitter {
    StreamSegment launch;
    int count = 0;
};
void startStream(Combat&, const CarModel&, const Driver&, Effect);
void updateStreams(Combat&, Scene&, std::span<Driver>);
} // namespace tm3
