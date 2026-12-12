#pragma once
#include "game/battle/flight.hpp"

namespace tm3 {
struct Combat;
// Rev 1 variant IDs differ from inventory slots. Distances use TER units.
// Turns and initial vertical offsets are Q12, durations are 30 Hz ticks.
struct Projectile {
    int speed, damage, turn, impulse, recoil;
    int sample, pitch;
    int rise, burst, trailWidth;
    vec3 tint;
    int spread = 0;
    bool fullTurn = false;
    int lifetime = 60;
    int lift = 0;
};
const Projectile& projectile(int variant);
void launch(Combat&, const Scene&, Driver&, int slot, int variant, int target, bool rear,
            Mount mount = Mount::Center, float height = 0);
void launchSpecial(Combat&, const Scene&, Driver&, int target, bool rear);
} // namespace tm3
