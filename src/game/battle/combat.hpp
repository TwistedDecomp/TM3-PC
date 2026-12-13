#pragma once
#include "game/battle/arcs.hpp"
#include "game/battle/beams.hpp"
#include "game/battle/projectile_frame.hpp"
#include "game/battle/sound.hpp"
#include "game/battle/streams.hpp"
#include "game/battle/vortex.hpp"
#include "game/drive.hpp"
#include <span>
namespace tm3 {
struct Trail {
    struct Section {
        vec3 left, top, right;
    };
    std::array<Section, 8> points{};
    glm::ivec3 colorStep{};
    int width = 0, count = 0, index = 0, samples = 0;
    void sample(vec3 p, const ProjectileFrame&);
};
struct Shot {
    vec3 position, velocity, color;
    int owner, target, slot, age, duration, damage;
    int turn;
    float impulse;
    int variant;
    // VehicleEffect stores a u16. The GTE reads a signed multiplier,
    // while Ricochet compares the full unsigned limit before bouncing.
    uint16_t speed = 0;
    ProjectileFrame frame{};
    Trail trail{};
    vec3 contactCenter{};
    int pendingVehicle = -1;
    Hit pendingTerrain{};
    unsigned voice = 0;
    vec3 hitPosition{};
    // The last completed BulletFlight segment, including any terrain clip.
    vec3 lineStart{}, lineEnd{};
    bool lateral() const { return variant == 4 || variant == 8 || variant == 17; }
    bool tumbling() const { return variant == 17 || variant == 22; }
    bool pending() const { return pendingVehicle >= 0 || pendingTerrain.found; }
    vec3 triggerPosition() const;
    bool detonable() const { return slot == Remote || slot == Eye || variant == 7 || variant == 16; }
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
struct WheelSpray {
    vec3 position;
    int material, shade, width, height, growth, frame, ticks;
    bool flip, visible = false;
    bool advance(const WheelSprite&);
};
struct FirePatch {
    vec3 position;
    unsigned age = 0; // completed 30 Hz sprite updates
    int width = 128;
    unsigned voice = 0;
};
struct Particle {
    vec3 position, step;
    int size, sequence, duration, age = 0;
    // updateEntityList first registers a new burst after its first update.
    // updateBurstParticle changes frames before incrementing its timer.
    static constexpr int firstUpdate = 2;
    bool visible() const { return age >= firstUpdate; }
    size_t frame(size_t count) const { return (age - firstUpdate) * count / duration; }
    bool advance();
};
struct TriangleParticle {
    vec3 position;
    glm::ivec3 velocity;
    float floor;
    int spin, angle = 0;
};
int selectTarget(const Scene&, std::span<const Driver>, size_t owner, bool rear);
struct Combat {
    std::vector<Shot> shots;
    std::vector<Shot> fading;
    uint32_t spreadSeed = 1;
    void advanceRicochet(Scene&, Shot&, std::span<Driver>);
    void steer(const Scene&, Shot&, std::span<Driver>);
    void advanceProjectile(Scene&, Shot&, std::span<Driver>);
    void advanceHead(const Scene&, Shot&, std::span<Driver>);
    void impact(const Scene&, Shot&, Driver*, const Hit&);
    std::vector<SpecialEffect> specials;
    std::vector<StreamEmitter> emitters;
    std::vector<StreamSegment> streams;
    std::vector<ArcNode> arcs;
    std::vector<MapBeam> beams;
    RotationQ12 radarDish;
    vec3 beamTint{};
    std::vector<Vortex> vortices;
    std::vector<TriangleParticle> triangles;
    unsigned nextVoice = 1;
    void burstAndTriangles(const Scene&, vec3);
    bool arcFlash = false;
    uint32_t effectSeed = 1;
    int randomEffect();
    int randomParticle();
    void startFire(vec3, int width = 128);
    void ignite(Driver&);
    std::vector<int> destroyed;
    std::vector<Fragment> fragments;
    unsigned tick = 0;
    std::vector<SoundEvent> sounds;
    std::vector<FirePatch> fires;
    std::vector<WheelSpray> sprays;
    bool sprayWheels(const Scene&, Driver&);
    std::vector<Particle> particles;
    void spawnParticle(const Scene&, vec3 position, int size, int sequence, vec3 velocity = {0, 256, 0},
                       int fps = 12);
    void scatterParticle(const Scene&, vec3 origin, int size);
    void wreckBurst(const Scene&, vec3 origin, int radius);
    void checkFireContacts(const Scene&, std::span<Driver>);
    void updateFire(const Scene&, std::span<Driver>);
    void updateDrop(Scene&, Shot&);
    void beginFrame();
    void beforeVehicles(Scene&, std::span<Driver>);
    void fire(const Scene&, std::span<Driver>, size_t, Controls);
    void freeze(const Scene&, std::span<Driver>, size_t);
    void fireSelected(const Scene&, std::span<Driver>, size_t, bool rear, int target);
    bool active(int owner, int slot) const;
    void placeMarker(const Scene&, const Driver&, int owner, int slot);
    void castGroundRays(Scene&, vec3 center);
    void detonate(Scene&, std::span<Driver>);
    void update(Scene&, std::span<Driver>);
    void damageObject(Scene&, int entry, int damage, vec3 point);
    uint32_t debrisSeed = 1, particleSeed = 1;
    std::vector<Debris> debris;
    void explode(const Scene&, const Driver&);
    void advanceDebris(const Scene&);
};
} // namespace tm3
