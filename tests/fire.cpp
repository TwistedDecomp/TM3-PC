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
    s.wheelSprites.resize(2);
    s.wheelSprites[1] = {3, 0, 28, 1, {{{}, 12}}};
    for (int i = 0; i < 4; ++i)
        s.models[0].parts.push_back({0, 0, {i % 2 ? 48 : -48, 22, i < 2 ? -84 : 84}, i});
    Combat wheels;
    s.effects[2].resize(10);
    s.spawns.push_back({{}, {0, 0, -1}});
    Driver car;
    car.reset(s, 0);
    car.velocity.x = 2000;
    expect(!wheels.sprayWheels(s, car), "water without the TER wheel sprite flag");
    s.collision.front().material = 1;
    car.reset(s, 0);
    // gteVecLength reports 1536 at 1541, then 1541 at 1542.
    car.velocity.x = 1541;
    expect(!wheels.sprayWheels(s, car), "slow water contact");
    car.velocity.x = 1542;
    expect(wheels.sprayWheels(s, car), "first fast wheel contact");
    expect(wheels.sprays.size() == 4 && wheels.sounds.size() == 4 && wheels.effectSeed == 1 &&
               wheels.sprays[2].position == vec3(48, 0, 84) &&
               wheels.sounds[3].position == vec3(-48, 0, 84) && wheels.sounds[3].sample == 28 &&
               wheels.sounds[3].pitch == SoundEvent::defaultPitch,
           "clockwise CAR wheel bases and positional splash sounds");
    car.suspension.supported.fill(false);
    expect(!wheels.sprayWheels(s, car), "unsupported wheels keep the cooldown");
    car.suspension.supported[2] = true;
    for (int i = 0; i < 5; ++i)
        expect(!wheels.sprayWheels(s, car), "splash cooldown");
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
    auto& spray = combat.sprays.at(0);
    expect(!spray.visible && spray.width == 768 && spray.height == 512 && spray.growth == 160,
           "initial splash dimensions");
    car.suspension.supported.fill(false);
    for (int i = 0; i < 11; ++i) {
        combat.beginFrame();
        combat.update(s, {&car, 1});
        combat.beginFrame();
        combat.update(s, {&car, 1});
    }
    expect(spray.visible && spray.width == 2187 && spray.height == 1392 && spray.growth == -16,
           "splash widens through zero growth");
    for (int i = 0; i < 13; ++i)
        expect(spray.advance(s.wheelSprites[1]) == (i < 12), "splash collapses below ground");
    s.wheelSprites[1].surface = 8;
    car.suspension.spriteCooldown.fill(0);
    car.suspension.supported.fill(true);
    s.models[0].parts.resize(1);
    car.velocity.x = 6000;
    Combat dry;
    expect(!dry.sprayWheels(s, car) && dry.sprays.size() == 1 && dry.sprays[0].height == 1280,
           "non-water spray and missing wheel parts");
}

void testSprayRender() {
    Scene s;
    s.spawns.push_back({{}, {0, 0, -1}});
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    s.wheelSprites.resize(1);
    auto& sprite = s.wheelSprites[0];
    sprite.frames = {{{{{1, 2}, {9, 2}, {1, 6}, {9, 6}}}, 17}, {{}, 18}};
    sprite.delay = 1;
    Match m(s);
    auto& spray =
        m.combat.sprays.emplace_back(WheelSpray{{0, 0, -384}, 0, 119, 768, 512, 160, 0, 1, true});
    Mesh mesh;
    Camera camera;
    buildEffects(mesh, s, m, camera);
    expect(mesh.empty(), "spray is hidden until its first update");
    spray.advance(sprite);
    auto ranges = buildEffects(mesh, s, m, camera);
    expect(ranges.opaqueEnd == 6 && mesh[0].position == vec3(-21, 31.5f, -288) &&
               mesh[4].position == vec3(21, 0, -288) && mesh[0].color == vec3(119 / 128.f) &&
               mesh[0].uv == glm::vec2(9, 2) && mesh[4].uv == glm::vec2(1, 6) && mesh[0].texture == 17,
           "opaque ground spray with depth bias, map shade and reversed texture");
    spray.advance(sprite);
    buildEffects(mesh, s, m, camera);
    expect(mesh[0].texture == 18 && spray.ticks == 1, "spray frame advances after delay plus one");
    spray.advance(sprite);
    spray.advance(sprite);
    expect(spray.frame == 0, "spray frame wraps");
    m.restart(s);
    expect(m.combat.sprays.empty(), "restart clears spray");
}

void testTurboSmoke() {
    Scene s;
    s.models.resize(2);
    s.effects[2].resize(10);
    Driver car;
    Combat combat;
    auto run = [&] {
        for (int i = 0; i < 2; ++i) {
            car.transmission.step(s.models[car.model].vehicle, {.turbo = true}, 0, car.model != 0);
            combat.beginFrame();
            combat.update(s, {&car, 1});
        }
    };
    car.transmission.energy = 40;
    car.position = {1.25f, 20.75f, -4};
    run();
    const auto& first = combat.particles.at(0);
    expect(combat.particles.size() == 1 && !first.visible() && first.size == 100 &&
               first.sequence == 2 && first.position == vec3(1, 21, -4) && combat.sounds.empty(),
           "silent turbo burst at the body transform");
    run();
    expect(!car.transmission.energy && combat.particles.size() == 1 && first.visible() &&
               first.position.y == 29,
           "last paid tick leaves only the previous smoke");
    car.transmission.boosting = false;
    car.transmission.energy = 20;
    combat.ignite(car);
    run();
    expect(!car.burnTicks && combat.particles.size() == 2 && combat.particles.back().size == 200,
           "last paid tick still puts out fire");
    car.model = 1;
    car.transmission.energy = 1;
    run();
    expect(car.transmission.energy == 1 && combat.particles.size() == 3 &&
               combat.particles.back().size == 100,
           "CPU smoke does not spend energy");
    car.vitals.health = 0;
    run();
    expect(combat.particles.size() == 3, "no new smoke from a destroyed car");
}
} // namespace

void testFire() {
    testSpread();
    testLifetime();
    testSplash();
    testTurboSmoke();
    testSprayRender();
}
