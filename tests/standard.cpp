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
        const auto& sound = c.sounds.front();
        expect(sound.pitch == pitches[slot] &&
                   sound.volume == (slot == Power || slot == Mortar ? 160 : 128) &&
                   sound.kind == SoundKind::Projectile && sound.voice &&
                   sound.voice == c.shots.front().voice,
               "projectile pitch, volume and sound owner");
        advance(slot == Ricochet ? 2 : 3);
        expect(c.shots.at(0).pendingVehicle == 1 && target.vitals.health == target.vitals.maximum,
               "first segment records contact before resolving it");
        advance(1);
        expect(c.shots.empty() && target.vitals.maximum - target.vitals.health == damage[slot],
               "direct hit base damage");
        expect(target.frozen == (slot == Freeze ? 180 : 0) &&
                   target.burnTicks == (slot == Napalm ? 121 : 0),
               "status on impact");
        if (slot == Ricochet)
            expect(target.velocity.y > 0, "Ricochet lift");
        if (slot == Fire) {
            expect(c.fading.size() == 1, "Fire trail retained on contact");
            auto& trail = c.fading.front().trail;
            expect(trail.index == 0 && trail.samples == 1, "impact preserves the last flight sample");
            advance(2);
            expect(trail.index == 0 && trail.samples == 2, "countdown continues the trail phase");
            advance(57);
            expect(!c.fading.empty(), "trail retained through the final half tick");
            advance(1);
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
    s.effects[5].resize(8);
    s.effectSizes[0] = {128, 128};
    for (auto slot : {Napalm, Mortar}) {
        expect(tracking(slot) == 0 && c.shots.at(0).frame.forward.x > 0, "delayed lateral tracking");
        auto spark = c.particles.at(0);
        auto offset = spark.position - c.shots.at(0).position;
        expect(spark.sequence == 5 && spark.size == 128 && spark.duration == 16 &&
                   offset.x == -offset.z && offset.y == 64 - int(offset.x) / 4 && spark.step.y >= 4 &&
                   spark.step.y <= 8.5f,
               "lateral projectile scatters a rising spark at one tick per frame");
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
    // Asymmetric rear corners, each scaled before taking their midpoint.
    auto& car = s.models.front();
    car.bounds = {{-65, 0, -90}, {81, 120, 155}};
    car.vehicle.widthAdjustment = 0;
    car.vehicle.lengthAdjustment = 2048;
    fire(Remote, {0, 0, -1000});
    auto p = c.shots.at(0).position;
    expect(p == vec3(4, 4, 116) && c.active(0, Remote), "Remote uses adjusted rear contacts");
    // The third elevation ends exactly on this wall. The debris uses the
    // first elevation of the third spoke, independently of the struck face.
    s.effects[0].resize(14);
    s.objects.resize(1);
    s.objects[0].frames[0].threshold = 500;
    s.collision.push_back({{-1, 0, 0},
                           {{{1954, 590, 110}, {1954, 590, 122}, {1954, 604, 122}, {1954, 604, 110}}},
                           4,
                           0,
                           0,
                           0});
    advance(2);
    expect(c.active(0, Remote), "owner does not trigger Remote");
    target.position = p;
    advance(1);
    expect(!c.active(0, Remote) && player.inventory.ammo[Remote] == 1, "opponent triggers Remote");
    expect(s.objects.front().damage == 500 && s.objects.front().destroyed() &&
               c.particles.back().position == p + vec3(0, -974, 1203) &&
               c.sounds.back().position == c.particles.back().position,
           "Remote casts integer scenery rays with the original debris origin");
    s.collision.pop_back();
    car.bounds = {};
    advance(2);
    auto hp = target.vitals.health;
    expect(hp < target.vitals.maximum && player.vitals.health < player.vitals.maximum,
           "blast includes owner");
    advance(40);
    expect(c.specials.empty() && target.vitals.health == hp, "blast hits once");
    // The Ricochet sphere is centered 64 above the segment midpoint.
    // The test car's radius is 138. Its center sits 64 below the ball.
    fire(Ricochet, {209, 0, -183});
    advance(1);
    expect(c.shots.at(0).contactCenter == vec3(0, 124, -183) && target.vitals.health == 4096,
           "outside Ricochet sphere");
    fire(Ricochet, {208, 0, -183});
    advance(1);
    auto recorded = target.position;
    expect(c.shots.at(0).pendingVehicle == 1 && target.vitals.health == 4096,
           "Ricochet records a pending sphere contact");
    target.position.x += 500;
    advance(2);
    expect(c.shots.empty() && target.vitals.health == 3696 && c.sounds.back().position == recorded,
           "Ricochet resolves at the saved vehicle origin on the next tick");

    fire(Ricochet, recorded);
    target.vitals.health = 400;
    advance(1);
    target.position.z -= 40;
    advance(2);
    expect(!target.vitals.alive() && target.fatalImpact == recorded,
           "fatal Ricochet centers the wreck blast at the recorded contact");

    auto wall = [&](float z, bool back = false) {
        float x = back ? -500 : 500;
        s.collision.push_back(
            {{0, 0, back ? -1.f : 1.f}, {{{-x, 0, z}, {x, 0, z}, {x, 500, z}, {-x, 500, z}}}, 4});
    };
    wall(-320);
    fire(Ricochet, {0, 0, -900});
    advance(2);
    expect(c.shots.at(0).velocity.y == -512, "Ricochet gravity");
    advance(1);
    expect(c.shots.at(0).position == vec3(0, 43, -206),
           "early wall contact reflects unused travel past the tick origin");
    s.collision.resize(1);
    wall(-380);
    fire(Ricochet, {0, 0, -900});
    advance(3);
    expect(c.shots.at(0).position == vec3(0, 43, -326) && c.shots.at(0).velocity.z > 0,
           "late wall contact reverses velocity using corrected endpoint");
    advance(5);
    expect(player.vitals.health == player.vitals.maximum, "Ricochet owner grace");
    auto& shot = c.shots.at(0);
    shot.age = 28;
    shot.position = {0, 12, 0};
    shot.velocity = {};
    advance(2);
    expect(!shot.pending(), "Ricochet still excludes owner on tick fifteen");
    advance(2);
    expect(shot.pendingVehicle == 0, "Ricochet accepts owner on tick sixteen");
    advance(1);
    expect(player.vitals.maximum - player.vitals.health == 400, "returning Ricochet damages owner");

    s.collision.resize(1);
    wall(-120);
    wall(-50, true);
    s.collision.back().surface = 7;
    fire(Ricochet, {0, 0, -900});
    advance(1);
    expect(c.shots.at(0).position.z == -108, "Ricochet retraces through two opposing walls");
    s.collision.back().material = 7;
    fire(Ricochet, {0, 0, -900});
    advance(1);
    expect(c.shots.empty(), "material seven absorbs the second reflection");
    s.collision.resize(1);
    wall(-110);
    wall(-90, true);
    fire(Ricochet, {0, 0, -900});
    advance(1);
    expect(c.shots.empty(), "fourth reflection resolves trapped Ricochet");

    s.collision.resize(1);
    s.missingTiles.set(33 * 64 + 32);
    fire(Ricochet, {0, 0, -900});
    c.shots.front().position.z = -1940;
    advance(1);
    expect(c.shots.empty(), "Ricochet stops with midpoint in a missing tile even when end is valid");
}
