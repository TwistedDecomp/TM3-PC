#include "game/battle/combat.hpp"
#include "test.hpp"
using namespace tm3;
void testCombat() {
    Scene scene;
    scene.models[0].name = "WARTHOG";
    scene.models[0].extent = {60, 120, 100};
    std::array<Driver, 2> drivers;
    auto& player = drivers[0];
    auto& other = drivers[1];
    other.position = {0, 0, -900};
    Combat combat;
    Controls input;
    input.primary = true;
    combat.fire(scene, drivers, 0, input);
    expect(combat.shots.size() == 1 && player.gunDelay == 8, "first shot");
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
    player.inventory.selected = Power;
    player.inventory.ammo[Power] = 1;
    player.inventory.cooldown = 0;
    combat.fire(scene, drivers, 0, input);
    for (int i = 0; i < 20; ++i)
        combat.update(scene, drivers);
    expect(other.vitals.health == hp && combat.shots.empty(), "terrain occludes shots");
    expect(!player.inventory.ammo[Power] && player.inventory.selected == Napalm,
           "automatic slot change");
    combat.explode(other);
    expect(combat.sounds.back().sample == 21, "destruction sound");
    for (int i = 0; i < 30; ++i)
        combat.beginFrame();
    expect(combat.bursts.empty(), "effects expire");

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
        combat.fire(scene, drivers, 0, input);
        combat.update(scene, drivers);
        expect(!combat.active(0, slot) && !player.inventory.ammo[slot], "detonation consumes ammo");
        if (slot == Rain)
            expect(combat.shots.size() == 6, "six rain effects");
        else
            expect(combat.specials.size() == 1, "detonated ring");
    }
    player = Driver{};
    player.regen = 3599;
    combat.fire(scene, drivers, 0, {});
    expect(player.inventory.ammo[Special] == 3 && !player.regen, "special recharge");
}
