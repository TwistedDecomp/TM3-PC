#include "game/battle/match.hpp"
#include "render/effects.hpp"
#include "test.hpp"

using namespace tm3;
namespace {
void testSpread() {
    Scene s;
    s.models.resize(3);
    std::array<Driver, 3> cars;
    for (size_t i = 0; i < cars.size(); ++i) {
        s.models[i].extent = {60, 120, 110};
        cars[i].model = i;
    }
    Combat combat;
    auto step = [&] {
        combat.beginFrame();
        combat.checkFireContacts(s, cars);
        combat.update(s, cars);
        combat.beginFrame();
        combat.update(s, cars);
    };
    auto& source = cars[0];
    auto& near = cars[1];
    auto& far = cars[2];
    float radius = near.collisionRadius(s) + 60;
    near.position.x = radius;
    far.position.x = 2 * (radius - 1);
    combat.ignite(source);
    step();
    step();
    expect(!near.burnTicks && source.burnTicks == 119, "own sprite and exact tangency do not refresh");
    near.position.x -= 1;
    step();
    expect(near.burnTicks == 120 && !far.burnTicks && near.turboDelay == -1 &&
               near.vitals.health == 4091 && near.playerHits.empty(),
           "vehicle fire spreads one hop and damage has no credited attacker");
    step();
    expect(far.burnTicks == 120 && near.burnTicks == 120 && near.burnAge == 2 && near.turboDelay >= 4 &&
               near.turboDelay <= 18 && near.vitals.health == 4086,
           "independent sprite age, repeated damage and CPU turbo response");
    source.position.x = -2000;
    far.position.x = 2000;
    auto voice = near.burnVoice;
    near.vitals.health = 5;
    step();
    expect(!near.vitals.alive() && !near.burnVoice && !near.burnTicks &&
               combat.sounds.at(1).voice == voice && !combat.sounds[1].pitch,
           "fatal burn releases its attached voice");
}

void testLifetime() {
    Scene s;
    s.spawns.push_back({{}, {0, 0, -1}});
    s.models.front().extent = {60, 160, 100};
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    s.effects[3] = {{{}, 31}, {{}, 32}};
    s.effects[5].resize(1);
    Match m(s);
    auto& combat = m.combat;
    auto& car = m.drivers.front();
    combat.startFire({3000, 0, 0});
    combat.ignite(car);
    int attached = 0, ground = 0;
    for (int i = 1; i <= 241; ++i) {
        m.step(s, {});
        m.step(s, {});
        for (auto& part : combat.particles) {
            if (part.age)
                continue; // Count spawns, excluding the preceding tick's visible spark.
            attached += part.size == 120;
            ground += part.size == 128;
        }
        if (i <= 3) {
            Mesh mesh;
            buildEffects(mesh, s, m, Camera{});
            auto origin = car.pivot(s);
            expect(mesh.back().texture == (i < 3 ? 31u : 32u) &&
                       mesh.back().position == origin - vec3(60, 0, 0) &&
                       combat.sounds.back().position == origin,
                   "flame, animation and attached sound follow the pivot");
        }
        expect(bool(car.burnTicks) == (i <= 120) && combat.fires.empty() == (i > 240),
               "removal on sprite updates 121 and 241");
    }
    expect(car.vitals.health == car.vitals.maximum - 605 && attached == 121 && ground == 121,
           "burn damage and final scattered particles");
}

void testSplash() {
    Scene s;
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4, 3});
    s.wheelSprites = {false, true};
    s.effects[2].resize(10);
    s.spawns.push_back({{}, {0, 0, -1}});
    Driver car;
    car.reset(s, 0);
    car.velocity.x = 2000;
    expect(!car.waterSplash(), "water without the TER wheel sprite flag");
    s.collision.front().material = 1;
    car.reset(s, 0);
    // gteVecLength reports 1536 at 1541, then 1541 at 1542.
    car.velocity.x = 1541;
    expect(!car.waterSplash(), "slow water contact");
    car.velocity.x = 1542;
    expect(car.waterSplash(), "first fast wheel contact");
    car.suspension.supported.fill(false);
    expect(!car.waterSplash(), "unsupported wheels keep the cooldown");
    car.suspension.supported[2] = true;
    for (int i = 0; i < 5; ++i)
        expect(!car.waterSplash(), "splash cooldown");
    car.velocity.x = 1500;
    car.response.active = true;
    car.response.points[3].velocity.x = 42 * 4096;
    Combat combat;
    combat.ignite(car);
    combat.beginFrame();
    combat.update(s, {&car, 1});
    expect(car.burnTicks == 121, "no water check on a half step");
    combat.beginFrame();
    combat.update(s, {&car, 1});
    expect(!car.burnTicks && car.vitals.health == car.vitals.maximum &&
               combat.particles.at(0).sequence == 2 && !combat.sounds.back().pitch,
           "left rear wheel motion extinguishes before damage");
}
} // namespace

void testFire() {
    testSpread();
    testLifetime();
    testSplash();
}
