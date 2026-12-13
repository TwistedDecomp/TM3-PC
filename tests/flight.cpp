#include "game/battle/combat.hpp"
#include "game/battle/projectiles.hpp"
#include "test.hpp"

using namespace tm3;
namespace {
void testRearRicochet(Scene& scene) {
    struct Rear {
        int drivingSpeed, launchLimit, deltaZ, spinY, spinZ;
    };
    // A stationary launch in world space rolls backwards. Once the car
    // outruns the shot the limit wraps, so falling speed affects the spin.
    constexpr Rear cases[]{
        {4750, 250, -250, 994, -3983}, {5000, 0, 0, -999, -3983}, {6200, 64336, 1200, 1380, -3867}};
    for (auto test : cases) {
        Combat combat;
        Driver driver;
        driver.velocity.z = -test.drivingSpeed;
        launch(combat, scene, driver, Ricochet, 5, -1, true);
        const auto& shot = combat.shots.front();
        expect(shot.speed == test.launchLimit && consoleVector(shot.velocity).z == test.deltaZ,
               "Ricochet keeps the unsigned limit and signed launch direction");
        for (int i = 0; i < 10; ++i)
            combat.update(scene, {&driver, 1});
        expect(shot.frame.forward == glm::ivec3(0, test.spinY, test.spinZ),
               "rear Ricochet spin after five ticks");
    }

    // The car is faster than its rear shot. The ball reaches a wall in
    // front of the car on tick four. The reflected velocity uses the
    // falling ball's speed, even though the original multiplier was -1200.
    scene.collision.push_back(
        {{0, 0, 1}, {{{-500, -500, -245}, {500, -500, -245}, {500, 500, -245}, {-500, 500, -245}}}, 4});
    Combat combat;
    Driver driver;
    driver.velocity.z = -6200;
    launch(combat, scene, driver, Ricochet, 5, -1, true);
    for (int i = 0; i < 8; ++i)
        combat.update(scene, {&driver, 1});
    const auto& shot = combat.shots.at(0);
    expect(shot.position == vec3(0, -42, -232) && shot.velocity == vec3(0, -2380, 550),
           "rear Ricochet uses falling speed for reflected travel");
    scene.collision.clear();
}

void testCountdown(Scene& scene) {
    // One-frame sprites make every emission observable for two PC steps.
    scene.effects[5].resize(1);
    scene.effectSizes[0] = {128, 128};
    for (int variant : {0, 4, 8, 17}) {
        Combat combat;
        Driver owner;
        launch(combat, scene, owner, Special, variant, -1, false);
        auto& shot = combat.shots.front();
        shot.position = {200, 200, -500};
        combat.impact(scene, shot, nullptr, {});
        combat.shots.clear();
        combat.fires.clear(); // Isolate the countdown from Napalm's ground fire.
        for (int frame = 1; frame <= 64; ++frame) {
            combat.beginFrame();
            combat.update(scene, {});
            expect(combat.fading.empty() == (frame >= 60), "trail countdown ends on tick 30");
            bool emitted = variant != 0 && frame >= 2 && frame < 62;
            bool visible = variant != 0 && frame >= 4 && frame < 64;
            expect(combat.particles.size() == size_t(emitted + visible),
                   "one new and one visible spark during countdown");
            if (emitted)
                expect(combat.particles.back().age == frame % 2, "spark emission every tick");
            if (visible) {
                const auto& part = combat.particles.front();
                expect(part.sequence == 5 && part.age == 2 + frame % 2 && part.visible() &&
                           part.position.x - 200 == -500 - part.position.z,
                       "countdown sparks rise at the fixed impact point");
            }
        }
    }
}
} // namespace

void testFlight() {
    Scene scene;
    scene.models.resize(2);
    scene.models.front().mounts[2] = {0, 60, -100};
    for (auto& model : scene.models)
        model.extent = {60, 120, 100};

    // Synthetic open-space launches checked against isolated US Rev 1
    // flight routines. Positions, velocity and forward column use PSX axes.
    struct Flight {
        int variant;
        bool rear;
        glm::ivec3 position, velocity, forward;
    };
    constexpr Flight cases[]{
        {0, false, {639, 115, 2392}, {539, -15, 5997}, {367, -11, 4083}},
        {2, false, {1126, 356, 2192}, {2750, 1022, 5244}, {1878, 698, 3580}},
        {4, false, {515, -107, 2185}, {362, 1682, 5213}, {168, 1460, 3853}},
        {5, false, {946, 1418, 1844}, {2292, 6996, 4370}, {1878, 2594, -2576}},
        {7, false, {894, -254, 2320}, {2169, -153, 5611}, {1476, -105, 3820}},
        {8, false, {227, -423, 1749}, {-76, 559, 4353}, {487, 730, 4003}},
        {14, false, {476, 37, 2025}, {566, -75, 4975}, {464, -62, 4082}},
        {17, false, {510, 9, 1997}, {410, 1796, 4687}, {229, 1655, 3760}},
        {18, false, {946, 296, 1844}, {2292, 852, 4370}, {1878, 698, 3580}},
        {21, false, {366, -36, 1642}, {706, -37, 3943}, {722, -38, 4037}},
        {1, true, {51, -135, -6447}, {-405, 49, -5998}, {-277, 33, -4099}},
        {3, true, {-54, -174, -4904}, {-53, 51, -4606}, {-48, 45, -4120}},
        {6, true, {-2552, -1179, -10426}, {-457, -350, -10010}, {-188, -144, -4107}},
        {15, true, {-104, -130, -5325}, {-59, 28, -5002}, {-49, 22, -4105}},
        {19, true, {-180, -167, -4358}, {50, 42, -4113}, {50, 42, -4113}},
        {20, true, {-122, -134, -5351}, {-219, 34, -5003}, {-180, 27, -4106}},
        {22, true, {-180, -137, -5340}, {-129, 35, -5003}, {-106, 28, -4106}},
        {23, true, {-129, -164, -6404}, {-8, 105, -6005}, {-6, 71, -4104}},
    };
    for (const auto& check : cases) {
        Combat combat;
        std::array<Driver, 2> drivers;
        auto& owner = drivers[0];
        owner.yaw = .43f;
        owner.up = glm::normalize(vec3(-.2f, 1, -.3f));
        auto& target = drivers[1];
        target.model = 1;
        target.up = glm::normalize(vec3(.3f, 1, -.24f));
        int slot = check.variant == 5 ? Ricochet : check.variant == 7 ? Rain : Special;
        launch(combat, scene, owner, slot, check.variant, 1, check.rear);
        auto& shot = combat.shots.front();
        // Rear launches run past the tick when the target leaves play.
        for (int tick = 1; tick <= (check.rear ? 33 : 12); ++tick) {
            target.position = {1200.f - 47 * tick, 40, (check.rear ? 1.f : -1.f) * (9200 + tick * 31)};
            if (tick == 1)
                expect(target.pivot(scene) == vec3(1169, 97, check.rear ? 9218 : -9244),
                       "banked vehicle pivot uses shifted half-height");
            if (tick == 33)
                target.vitals.health = 0;
            for (int frame = 0; frame < 2; ++frame) {
                combat.beginFrame();
                combat.update(scene, drivers);
                expect(combat.shots.size() == 1, "open-space shot in flight");
            }
        }
        expect(consoleVector(shot.position) == check.position &&
                   consoleVector(shot.velocity) == check.velocity && shot.frame.forward == check.forward,
               "oblique projectile flight with a moving target");
    }
    testRearRicochet(scene);
    testCountdown(scene);
}
