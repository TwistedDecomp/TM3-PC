#include "game/battle/combat.hpp"
#include "test.hpp"
using namespace tm3;

void testStandard() {
    Scene s;
    s.models.resize(2);
    for (auto& model : s.models) {
        model.extent = {60, 120, 110};
        model.mounts[2] = {0, 60, -100};
    }
    s.collision.push_back(
        {{0, 1, 0},
         {{{-20000, 0, 20000}, {20000, 0, 20000}, {20000, 0, -20000}, {-20000, 0, -20000}}},
         4});
    Combat c;
    std::array<Driver, 2> drivers;
    auto& player = drivers.front();
    auto& target = drivers.back();
    auto fire = [&](int slot, vec3 victim) {
        c = {};
        drivers = {};
        target.model = 1;
        target.position = victim;
        player.inventory.selected = slot;
        player.inventory.ammo[slot] = 2;
        Controls input;
        input.secondary = true;
        c.fire(s, drivers, 0, input);
        expect(c.shots.size() == 1 && c.sounds.size() == 1, "launch one projectile with sound");
        expect(player.inventory.cooldown() == (slot == Speed ? 12 : 60), "standard cooldown");
    };
    auto advance = [&](int frames) {
        while (frames--) {
            c.beginFrame();
            c.update(s, drivers);
        }
    };
    constexpr int damage[] = {300, 400, 800, 200, 600, 0, 400, 80, 200, 500};
    constexpr int pitches[] = {1880, 1560, 1180, 1180, 2000, 0, 1180, 1280, 880, 1180};
    for (int slot : {Fire, Homing, Power, Freeze, Napalm, Ricochet, Speed, Mortar}) {
        fire(slot, {0, 0, -235});
        expect(player.velocity.z > 0 && player.inventory.ammo[slot] == 1, "recoil and ammo");
        expect(c.sounds.front().pitch == pitches[slot], "launch sound pitch");
        advance(1);
        expect(c.shots.empty() && target.vitals.maximum - target.vitals.health == damage[slot],
               "direct hit base damage");
        expect(target.frozen == (slot == Freeze ? 180 : 0) &&
                   target.burning == (slot == Napalm ? 240 : 0),
               "status on impact");
        if (slot == Ricochet)
            expect(target.velocity.y > 0, "Ricochet lift");
        if (slot == Fire) {
            expect(c.fading.size() == 1, "Fire trail retained on contact");
            advance(60);
            expect(c.fading.empty(), "Fire trail cleanup");
        }
    }
    auto tracking = [&](int slot) {
        fire(slot, {1600, 0, -3000});
        advance(1);
        expect(c.shots.at(0).velocity.x == 0, "steering waits for console tick");
        advance(1);
        return c.shots.at(0).velocity.x;
    };
    float weak = tracking(Fire), strong = tracking(Homing);
    expect(weak == 448 && strong == 936 && tracking(Speed) == 148 && tracking(Power) == 0,
           "first Q12 turn per weapon");
    tracking(Homing);
    auto velocity = c.shots.at(0).velocity;
    target.vitals.health = 0;
    advance(4);
    expect(c.shots.at(0).velocity == velocity, "lost target stops guidance");
    for (auto slot : {Napalm, Mortar}) {
        expect(tracking(slot) == 0 && c.shots.at(0).heading.x > 0, "delayed lateral tracking");
        advance(2);
        expect(c.shots.at(0).velocity.x > 0, "lateral motion on next tick");
        fire(slot, {10000, 0, 0});
        for (int i = 0; i < 160 && !c.shots.empty(); ++i)
            advance(1);
        expect(c.shots.empty() && c.specials.size() == 1, "arcing shot hits road");
        advance(2);
        expect(c.specials.at(0).radius == (slot == Napalm ? 384 : 128), "blast growth");
        expect(c.fires.size() == (slot == Napalm ? 3 : 0), "Napalm leaves ground fire");
    }
    fire(Remote, {0, 0, -1000});
    auto p = c.shots.at(0).position;
    expect(p.z > 0 && std::abs(p.y) < .01f && c.active(0, Remote), "Remote placed on road behind car");
    advance(2);
    expect(c.active(0, Remote), "owner does not trigger Remote");
    target.position = p;
    advance(1);
    expect(!c.active(0, Remote) && player.inventory.ammo[Remote] == 1, "opponent triggers Remote");
    advance(2);
    auto hp = target.vitals.health;
    expect(hp < target.vitals.maximum && player.vitals.health < player.vitals.maximum,
           "blast includes owner");
    advance(40);
    expect(c.specials.empty() && target.vitals.health == hp, "blast hits once");
    s.collision.push_back(
        {{0, 0, 1}, {{{-500, 0, -320}, {500, 0, -320}, {500, 500, -320}, {-500, 500, -320}}}, 4});
    fire(Ricochet, {0, 0, -900});
    advance(2);
    expect(c.shots.at(0).velocity.y == -512, "Ricochet gravity");
    advance(1);
    expect(c.shots.at(0).velocity.z > 0, "Ricochet reverses at wall");
    advance(5);
    expect(player.vitals.health == player.vitals.maximum, "Ricochet owner grace");
    auto& shot = c.shots.at(0);
    shot.age = 32;
    shot.position = {0, 12, 0};
    advance(1);
    expect(player.vitals.maximum - player.vitals.health == 400, "returning Ricochet damages owner");
}
