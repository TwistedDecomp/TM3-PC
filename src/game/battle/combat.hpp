#pragma once
#include "game/drive.hpp"
#include <span>
namespace tm3 {
struct Shot {
    vec3 position, velocity, color;
    int owner, target, slot, age, duration, damage;
    float turn, impulse;
    int variant;
};
struct Burst {
    vec3 position;
    float radius;
    int age = 0;
};
struct SoundEvent {
    int sample, pitch;
    vec3 position;
};
int selectTarget(std::span<const Driver>, size_t owner, bool rear);
struct Combat {
    std::vector<Shot> shots;
    std::vector<Burst> bursts;
    std::vector<SoundEvent> sounds;
    void beginFrame();
    void fire(const Scene&, std::span<Driver>, size_t, Controls);
    void update(const Scene&, std::span<Driver>);
    void explode(const Driver&);
};
} // namespace tm3
