#pragma once
#include "game/battle/specials.hpp"
#include "game/drive.hpp"
#include <span>
namespace tm3 {
struct Shot {
    vec3 position, velocity, color;
    int owner, target, slot, age, duration, damage;
    float turn, impulse;
    int variant;
    bool detonable() const { return slot == Remote || variant == 7 || variant == 16; }
};
struct Fragment {
    MeshRange range;
    vec3 center, velocity;
    int age = 0;
};
struct Debris {
    size_t model;
    MeshRange range;
    glm::mat3 basis;
    vec3 offset, position, previous, velocity, axis;
    float spin, radius;
    int traceDelay, age = 0;
};
struct Burst {
    vec3 position;
    float radius;
    int age = 0;
    int sequence = 0;
};
struct FirePatch {
    vec3 position;
    int age = 0;
    int duration = 480;
    int width = 128;
};
struct Particle {
    vec3 position, step;
    int size, sequence, duration, age = 0;
};
struct SoundEvent {
    int sample, pitch;
    vec3 position;
};
int selectTarget(std::span<const Driver>, size_t owner, bool rear);
struct Combat {
    std::vector<Shot> shots;
    std::vector<SpecialEffect> specials;
    std::vector<int> destroyed;
    std::vector<Fragment> fragments;
    unsigned tick = 0;
    std::vector<Burst> bursts;
    std::vector<SoundEvent> sounds;
    std::vector<FirePatch> fires;
    std::vector<Particle> particles;
    void spawnParticle(const Scene&, vec3 position, int size, int sequence, vec3 velocity = {0, 256, 0});
    void updateFire(const Scene&, std::span<Driver>);
    void updateDrop(Scene&, Shot&);
    void beginFrame();
    void fire(const Scene&, std::span<Driver>, size_t, Controls);
    bool active(int owner, int slot) const;
    void detonate(Scene&, std::span<Driver>);
    void update(Scene&, std::span<Driver>);
    void damageObject(Scene&, int entry, int damage, vec3 point);
    uint32_t debrisSeed = 1;
    std::vector<Debris> debris;
    void explode(const Scene&, const Driver&);
    void advanceDebris(const Scene&);
};
} // namespace tm3
