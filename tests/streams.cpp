#include "game/battle/match.hpp"
#include "test.hpp"
using namespace tm3;
void testStreams() {
    Scene s;
    s.effects[0].resize(14);
    s.effectSprites[2].resize(3);
    s.models.resize(3);
    for (auto& model : s.models) {
        model.extent = {60, 120, 110};
        model.mounts[2] = {0, 60, -100};
    }
    std::array<Driver, 3> cars;
    Combat combat;
    auto start = [&](const char* name) {
        combat = {};
        cars = {};
        s.models[0].name = name;
        cars[1].model = 1;
        cars[2].model = 2;
        cars[1].position = {0, 0, -225};
        cars[2].position = {0, 0, -485};
        Controls input;
        input.secondary = true;
        combat.fire(s, cars, 0, input);
    };
    auto step = [&](int ticks) {
        for (int i = 0; i < ticks * 2; ++i) {
            combat.beginFrame();
            combat.update(s, cars);
        }
    };
    start("THUMPER");
    step(1);
    auto first = combat.streams.at(0);
    expect(first.step == vec3(0, 0, -132) && first.position == vec3(0, 60, -232) && first.frame == 1 &&
               first.width() == 132 && !cars[0].burnTicks,
           "wave center mount, step and texture");
    expect(cars[1].vitals.health == 4080 && cars[1].velocity.z < 0, "wave contact damage");
    expect(cars[1].playerHits == std::vector<int>{16}, "traveling wave credits the player");
    step(2);
    expect(combat.streams.size() == 3 && combat.streams[1].frame == 2 && combat.streams[2].frame == 0 &&
               cars[2].vitals.health < 4096 && cars[1].vitals.health < 4064,
           "wave cycling, repeat contact and penetration");
    step(12);
    expect(combat.specials.empty() && combat.streams.size() == 15, "15 waves emitted");
    step(16);
    expect(combat.streams.empty() && cars.front().vitals.health == 4096,
           "wave expiry and owner protection");

    start("FIRE");
    cars[0].velocity = {600, 0, -600};
    step(1);
    first = combat.streams.front();
    expect(first.step == vec3(0, 0, -99) && first.midpoint().z == std::trunc(first.position.z + 49.5f) &&
               first.position.x == 0 && first.position.z >= -206 && first.position.z <= -191 &&
               first.width() == 88 && first.frame == 13,
           "flame longitudinal jitter and inherited motion");
    expect(cars[1].vitals.health == 4092 && cars[1].burnTicks == 121 && cars[1].turboDelay == -1,
           "initial flame hit");
    step(1);
    expect(cars[1].playerHits.empty(), "flame contact has no credited attacker");
    int wait = cars[1].turboDelay;
    expect(wait >= 4 && wait <= 18, "repeat burn schedules turbo");
    Pursuit ai;
    Combat clock;
    auto boost = [&]() {
        clock.beginFrame();
        Controls input;
        ai.combatInput(s, cars[1], cars, clock, input);
        return input.turbo;
    };
    for (int i = 0; i < 2 + wait * 8; ++i)
        expect(!boost(), "wait for turbo response");
    for (int i = 0; i < 32; ++i)
        expect(boost(), "four-phase turbo response");
    expect(!boost(), "turbo response ends");
    step(14);
    expect(combat.streams.front().frame == 2 && combat.streams.front().width() == 208,
           "flame animation holds at frame two");
    step(15);
    expect(combat.specials.size() == 1, "flame old-age lifetime test");
    step(1);
    expect(combat.specials.empty() && combat.streams.back().age == 1, "final flame at tick 32");
    step(16);
    expect(combat.streams.empty(), "flames clear");
    s.collision.push_back(
        {{0, 0, 1}, {{{-500, 0, -140}, {500, 0, -140}, {500, 500, -140}, {-500, 500, -140}}}, 4, 0, 0});
    s.objects.emplace_back().frames[0].threshold = 1000;
    for (bool wave : {false, true}) {
        start(wave ? "THUMPER" : "FIRE");
        s.objects.front().damage = 0;
        step(1);
        expect(s.objects.front().damage == (wave ? 16 : 4) && cars[1].vitals.health == 4096 &&
                   combat.streams.empty(),
               "stream strikes scenery before reaching car");
    }

    s.collision.clear();
    s.missingTiles.set(33 * 64 + 32);
    for (auto name : {"FIRE", "DARKSIDE", "THUMPER"}) {
        start(name);
        for (auto& car : cars)
            car.position.z -= 900;
        step(1);
        expect(cars[1].vitals.health == 4096 && combat.streams.empty(),
               "missing destination tile consumes the stream before vehicle contact");
    }
}
