#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include <algorithm>

namespace tm3 {
namespace {
vec3 burstPosition(vec3 p) {
    auto v = consoleVector(p);
    return worldVector({int16_t(v.x), int16_t(v.y), int16_t(v.z)});
}
} // namespace

bool Particle::advance() {
    position += step;
    if (!(++age & 1))
        position = burstPosition(position);
    return age < firstUpdate + duration;
}

void Combat::spawnParticle(const Scene& s, vec3 p, int size, int sequence, vec3 velocity, int fps) {
    // initializeBurstParticle anchors odd-numbered sets at the bottom.
    // The trail and scattered sparks share set 5 but use different frame rates.
    // burstAttachments pairs each explosion layer with its own sample.
    // The sound uses the spawn origin, before the odd-set height adjustment.
    p = burstPosition(p);
    if (sequence == 0 || sequence == 1)
        sounds.push_back({0, 1000, p, 0, 256, SoundKind::Burst});
    int ticksPerFrame = 30 / std::clamp(fps, 1, 30);
    int duration = 2 * ticksPerFrame * int(s.effects[sequence].size());
    if (!duration)
        return;
    if (sequence & 1)
        p = burstPosition(p + vec3(0, size / 2, 0));
    auto step = (consoleVector(velocity) * 136 + 2048) >> 12;
    particles.push_back({p, worldVector(step) * .5f, size, sequence, duration});
}

// Keep cosmetic draws from changing weapons and CPU turbo delays while
// the PC simulates a different number of entities per tick.
int Combat::randomParticle() {
    particleSeed = particleSeed * 0x41c64e6du + 0x3039u;
    return int(particleSeed >> 16 & 32767);
}

void Combat::scatterParticle(const Scene& s, vec3 origin, int size) {
    // spawnScatteredRisingParticle uses two draws and a signed integer offset.
    if (!size || s.effects[5].empty())
        return;
    int speed = std::max(128, size * 4);
    int spread = std::max(32, size / 2);
    int rise = speed - randomParticle() % (speed / 2);
    int offset = randomParticle() % spread - spread / 2;
    spawnParticle(s, origin + vec3(offset, -(offset / 4), -offset), size, 5, {0, rise, 0}, 30);
}

void Combat::wreckBurst(const Scene& s, vec3 origin, int radius) {
    // vehicle_explode.c and model_debris.c share the two-layer burst.
    spawnParticle(s, origin, 2 * radius, 0);
    spawnParticle(s, origin + vec3(0, radius, 0), 2 * radius, 2);
}

void Combat::burstAndTriangles(const Scene& s, vec3 p) {
    spawnParticle(s, p, 1200, 0, {0, 700, 0});
    spawnParticle(s, p, 1200, 1, {});
    float floor = groundHeight(s, {p.x, 16384, p.z}) - 32;
    auto component = [&]() {
        int v = randomEffect();
        return (v & 1) ? v - 32768 : v;
    };
    for (int i = 0; i < 12; ++i) {
        int x = component(), y = randomEffect(), z = component();
        triangles.push_back({p, {2 * x, y, -2 * z}, floor, z % 16});
    }
}
} // namespace tm3
