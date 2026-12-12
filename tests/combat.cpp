#include "game/battle/combat.hpp"
#include "test.hpp"
using namespace tm3;
namespace {
void testDestructionRing() {
    Scene scene;
    scene.models.resize(2);
    auto& model = scene.models[1];
    model.extent = {100, 120, 180};
    model.bounds = {{-100, 0, -80}, {40, 120, 180}};
    scene.models[0].extent = {60, 120, 100};
    std::array<Driver, 2> cars;
    auto& victim = cars[1];
    victim.model = 1;
    victim.vitals.health = 10;
    victim.position = {0, 0, -330};
    victim.yaw = glm::radians(180.f);
    Combat combat;
    auto advance = [&](int frames) {
        while (frames--) {
            combat.beginFrame();
            combat.update(scene, cars);
        }
    };
    auto fire = [&](float x) {
        combat.shots.push_back({{x, 60, -180}, {0, 0, -6144}, {}, 0, -1, -1, 0, 360, 10, 0, 0, -1});
        advance(3);
        expect(victim.vitals.alive(), "vehicle hits resolve on the next console tick");
        advance(1);
    };
    fire(-55);
    expect(victim.vitals.alive(), "shot clears narrow side of asymmetric bounds");
    fire(0);
    expect(!victim.vitals.alive() && victim.fatalImpact &&
               glm::distance(*victim.fatalImpact, vec3(0, 60, -250)) < .01f,
           "fatal shot stops at actual front face");
    scene.effects[0].resize(14);
    scene.effects[2].resize(10);
    combat.explode(scene, victim);
    auto& ring = combat.specials.at(0);
    expect(ring.owner == -1 && ring.position == *victim.fatalImpact && ring.radiusScale == 0x555 &&
               ring.texture == 5 && combat.particles.at(0).size == 318 &&
               combat.particles[0].position == ring.position &&
               combat.particles.at(1).position == ring.position + vec3(0, 159, 0) &&
               combat.particles[1].sequence == 2,
           "impact-centered blast and CAR diagonal");
    advance(2);
    expect(ring.radius == 128 && cars[0].collisionRadius(scene) == 130, "death ring reaches sphere");
    expect(cars[0].vitals.health == 4096 - (256 - 256 * 249 / 2048) && cars[0].velocity.z > 0 &&
               cars[0].velocity.y > 0,
           "death ring attenuates damage and lifts survivor");
    advance(60);
    expect(combat.specials.empty() && cars[0].vitals.health == 3871, "single contact and ring expiry");
    victim.fatalImpact.reset();
    victim.yaw = 0;
    victim.response.active = true;
    victim.response.origin = {5.6f, -2.3f, 7.8f};
    combat.explode(scene, victim);
    expect(combat.specials.front().position == vec3(6, -2, -322),
           "non-projectile deaths use the integer sprung body origin");
}
} // namespace
void testCombat() {
    testDestructionRing();
    Scene scene;
    scene.models[0].name = "WARTHOG";
    scene.models[0].mounts = {{{-40, 60, -55}, {40, 60, -55}, {0, 60, -100}}};
    scene.models[0].extent = {60, 120, 100};
    std::array<Driver, 2> drivers;
    auto& player = drivers[0];
    auto& other = drivers[1];
    other.position = {0, 0, -900};
    Combat combat;
    Controls input;
    input.primary = true;
    combat.fire(scene, drivers, 0, input);
    expect(combat.shots.size() == 1 && player.gunDelay == 8 &&
               combat.shots[0].position == vec3(-40, 60, -55),
           "first shot");
    {
        auto held = combat;
        auto copy = drivers;
        for (int i = 0; i < 8; ++i)
            held.fire(scene, copy, 0, input);
        expect(held.shots.size() == 2 && held.shots.back().position == vec3(40, 60, -55),
               "alternate gun mount every four ticks");
    }
    for (int i = 0; i < 10; ++i)
        combat.update(scene, drivers);
    expect(other.vitals.health == 4086 && combat.shots.empty(), "swept vehicle hit");
    combat.fire(scene, drivers, 0, input);
    expect(combat.shots.empty(), "shot delay");
    input.primary = false;
    input.secondary = true;
    combat.fire(scene, drivers, 0, input);
    expect(combat.shots.size() == 3 && player.inventory.ammo[Special] == 1, "Warthog volley");
    for (int i = 0; i < 20; ++i)
        combat.update(scene, drivers);
    expect(other.vitals.health < 4086 - 3 * 130 && combat.shots.empty(), "volley damage grows with age");
    scene.collision.push_back(
        {{0, 0, 1}, {{{-500, 0, -320}, {500, 0, -320}, {500, 500, -320}, {-500, 500, -320}}}, 4});
    auto hp = other.vitals.health;
    combat.fire(scene, drivers, 0, {});
    player.inventory.selected = Power;
    player.inventory.ammo[Power] = 1;
    player.inventory.cooldown() = 0;
    combat.fire(scene, drivers, 0, input);
    for (int i = 0; i < 20; ++i)
        combat.update(scene, drivers);
    expect(other.vitals.health == hp && combat.shots.empty(), "terrain occludes shots");
    expect(!player.inventory.ammo[Power] && player.inventory.selected == Napalm,
           "automatic slot change");
    scene.models[0].car.resize(3);
    scene.models[0].car[0].position = {15, 80, 0};
    scene.models[0].damagedParts.push_back({0, 3, {}, -1, {0, 80, 0}});
    other.velocity = {};
    scene.effects[0].resize(14);
    scene.effects[2].resize(10);
    combat.explode(scene, other);
    expect(combat.sounds.back().sample == 21, "destruction sound");
    expect(combat.debris.size() == 1 && combat.debris[0].position.y == 80 &&
               combat.debris[0].velocity.y > 0,
           "damaged part launched at CAR origin");
    scene.collision.push_back(
        {{0, 1, 0}, {{{-5000, 0, 5000}, {5000, 0, 5000}, {5000, 0, -5000}, {-5000, 0, -5000}}}, 4});
    auto before = combat.particles.size();
    for (int i = 0; i < 180; ++i)
        combat.advanceDebris(scene);
    expect(combat.debris.empty() && combat.particles.size() == before + 2, "debris hits terrain");
    expect(combat.sounds.back().sample == 0 && combat.particles.back().sequence == 2,
           "debris explosion and smoke");
    for (int i = 0; i < 55; ++i)
        combat.beginFrame();
    expect(combat.particles.size() == 2 && combat.particles.front().sequence == 0,
           "smoke finishes before the longer explosion sequence");
    combat.beginFrame();
    expect(combat.particles.empty(), "effects expire");

    scene.collision.clear();
    other.position.z = -5000;
    for (int slot : {Remote, Rain, Special}) {
        scene.models[0].name = "SWEET";
        combat = {};
        player = Driver{};
        player.inventory.selected = slot;
        player.inventory.ammo[slot] = 1;
        combat.fire(scene, drivers, 0, input);
        combat.update(scene, drivers);
        expect(combat.active(0, slot) && player.inventory.ammo[slot] == 1, "armed item");
        combat.fire(scene, drivers, 0, input);
        combat.update(scene, drivers);
        expect(combat.active(0, slot), "hold does not detonate");
        combat.fire(scene, drivers, 0, {});
        combat.beginFrame();
        combat.fire(scene, drivers, 0, input);
        if (slot == Special)
            expect(combat.sounds.at(0).sample == carSoundBase && combat.sounds.front().pitch == 1200,
                   "Sweet Tooth repeats the special sound on manual detonation");
        combat.update(scene, drivers);
        expect(!combat.active(0, slot) && !player.inventory.ammo[slot], "detonation consumes ammo");
        if (slot == Rain)
            expect(combat.shots.size() == 6, "six rain effects");
        else
            expect(combat.specials.size() == 1, "detonated ring");
    }
    player = Driver{};
    player.inventory.selected = Fire;
    player.inventory.cooldown() = 1;
    combat.fire(scene, drivers, 0, input);
    expect(!player.inventory.cooldown() && player.inventory.ammo[Fire] == 2,
           "last cooldown step does not accept a shot");
    combat.fire(scene, drivers, 0, {});
    combat.fire(scene, drivers, 0, input);
    expect(player.inventory.ammo[Fire] == 1, "next press fires");
    player.inventory.cycle(1);
    expect(player.inventory.cooldown() == 60, "cycling keeps delay");
}
