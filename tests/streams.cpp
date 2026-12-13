#include "game/battle/match.hpp"
#include "render/effects.hpp"
#include "test.hpp"
using namespace tm3;
namespace {
void testStreamGrid() {
    Scene s;
    s.models.front().extent = {60, 120, 110};
    s.spawns.push_back({{}, {0, 0, -1}});
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    s.effects[0].resize(14);
    s.effectSprites[2].resize(3);
    Match match(s);
    auto& combat = match.combat;
    auto& car = match.drivers.front();
    auto incoming = [&](Effect kind, int age) -> StreamSegment& {
        auto& part = combat.streams.emplace_back(StreamSegment{kind, 1});
        part.age = age;
        part.center = part.position = consoleVector(car.pivot(s));
        return part;
    };
    int radius = car.collisionRadius(s);
    // Wave width grows independently of the fixed minimum contact extent.
    auto& tangent = incoming(Effect::Wave, 15);
    tangent.center.x = tangent.position.x = radius + 100;
    match.step(s, {});
    expect(car.vitals.health == 4096, "exact wave tangency is excluded even at full width");
    --combat.streams[0].center.x;
    match.step(s, {});
    expect(car.vitals.health == 4096, "contacts run only before the first vehicle half-step");
    match.step(s, {});
    expect(car.vitals.health == 4080 && combat.streams.empty(),
           "last registered wave deals damage despite zero tint");

    auto& fast = incoming(Effect::Wave, 1);
    fast.center.x += radius + 140;
    fast.step.z = 320;
    match.step(s, {});
    match.step(s, {});
    expect(car.vitals.health == 4064, "half the swept distance can exceed the wave minimum");
    combat.streams.clear();

    // The old boost flag must not protect a driver after release.
    match.step(s, {.turbo = true});
    incoming(Effect::Flame, 1);
    match.step(s, {});
    expect(car.vitals.health == 4060 && car.burnTicks == 121, "release before a new flame hit");
    match.step(s, {});
    match.step(s, {.turbo = true});
    expect(car.vitals.health == 4051 && !car.burnTicks,
           "current boost puts out fire but still takes direct contact damage");

    combat.streams.clear();
    match.step(s, {});
    car.vitals.health = 16;
    incoming(Effect::Wave, 1);
    match.step(s, {});
    expect(!car.vitals.alive() && car.vitals.respawn == Vitals::delay && car.vitals.reserves == 1 &&
               combat.specials.size() == 1 && combat.specials.front().kind == Effect::Blast &&
               combat.sounds.back().sample == 21,
           "fatal wave before movement creates one wreck");
    match.step(s, {});
    expect(car.vitals.respawn == Vitals::delay - 1 && combat.specials.size() == 1,
           "respawn countdown starts on the next frame");
}

void testStreamDrawing() {
    Scene s;
    s.spawns.push_back({{}, {0, 0, -1}});
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    s.effects[0] = {{{}, 21}, {{}, 22}, {{}, 23}};
    s.effectSprites[2] = {{{}, 31}};
    Match m(s);
    Mesh mesh;
    Camera camera;
    auto& part = m.combat.streams.emplace_back(StreamSegment{Effect::Flame, 0});
    part.position = {0, -50, 512};
    part.step = {-5, 0, 79};
    part.frame = 2;
    buildEffects(mesh, s, m, camera);
    expect(mesh.empty(), "a new flame has no draw packet");
    updateStreams(m.combat, s, m.drivers);
    auto ranges = buildEffects(mesh, s, m, camera);
    expect(mesh.size() == 12 && ranges.billboardStart == 0 && mesh[0].texture == 23 &&
               mesh[0].position == vec3(-46, 94, -551) && mesh[6].position == vec3(-49, 94, -591),
           "flame draws at signed midpoint and endpoint");
    part.kind = Effect::Wave;
    part.center = {0, 0, 512};
    part.frame = 0;
    part.basis.right = {0, 4096, 0};
    part.basis.down = {-4096, 0, 0};
    ranges = buildEffects(mesh, s, m, camera);
    expect(mesh.size() == 6 && ranges.billboardStart == 6 && mesh[0].texture == 31 &&
               mesh[0].position == vec3(10, 33, -256) && mesh[4].position == vec3(-10, -33, -256) &&
               mesh[0].color == vec3(60 / 128.f),
           "wave draws with its launch roll and first fade step");
    s.missingTiles.set(32 * 64 + 32);
    buildEffects(mesh, s, m, camera);
    expect(mesh.empty(), "a missing midpoint tile cannot register a wave for drawing");
}
} // namespace

void testStreams() {
    testStreamGrid();
    testStreamDrawing();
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
            combat.beforeVehicles(s, cars);
            combat.update(s, cars);
        }
    };
    start("THUMPER");
    step(1);
    expect(combat.streams.size() == 1 && !combat.streams.front().registered(s) &&
               combat.streams.front().position == glm::ivec3(0, -60, 100) &&
               cars[1].vitals.health == 4096,
           "new wave waits outside the active list");
    step(1);
    auto first = combat.streams.at(0);
    expect(first.step == glm::ivec3(0, 0, 132) && first.position == glm::ivec3(0, -60, 232) &&
               first.center == glm::ivec3(0, -60, 166) && first.frame == 1 && first.registered(s) &&
               first.width() == 132 && !cars[0].burnTicks && cars[1].vitals.health == 4096,
           "wave center mount, step and texture");
    step(1);
    expect(cars[1].vitals.health == 4080 && cars[1].velocity.z < 0, "wave contact damage");
    expect(cars[1].playerHits == std::vector<int>{16}, "traveling wave credits the player");
    step(2);
    expect(combat.streams.size() == 5 && combat.streams[1].frame == 2 && combat.streams[2].frame == 0 &&
               cars[2].vitals.health < 4096 && cars[1].vitals.health < 4064,
           "wave cycling, repeat contact and penetration");
    step(10);
    expect(combat.emitters.at(0).count == 15 && combat.streams.size() == 15, "15 waves emitted");
    step(1);
    expect(combat.emitters.empty() && combat.streams.size() == 15,
           "emitter expires after the last wave");
    step(16);
    expect(combat.streams.empty() && cars.front().vitals.health == 4096,
           "wave expiry and owner protection");

    start("FIRE");
    cars[0].velocity = {600, 0, -600};
    step(2);
    first = combat.streams.front();
    expect(first.step == glm::ivec3(0, 0, 99) && first.center.z == (2 * first.position.z - 99) / 2 &&
               first.position.x == 0 && first.position.z <= 206 && first.position.z >= 191 &&
               first.width() == 88 && first.frame == 13,
           "flame longitudinal jitter and inherited motion");
    expect(cars[1].vitals.health == 4096 && !cars[1].burnTicks, "no flame hit on registration");
    combat.beginFrame();
    combat.beforeVehicles(s, cars);
    expect(cars[1].vitals.health == 4092 && cars[1].burnTicks == 121 && cars[1].turboDelay == -1,
           "initial flame hit");
    combat.update(s, cars);
    combat.beginFrame();
    combat.update(s, cars);
    expect(cars[1].vitals.health == 4087 && cars[1].burnTicks == 120,
           "first flame contact and burn damage share a tick");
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
    step(13);
    expect(combat.streams.front().frame == 2 && combat.streams.front().width() == 208,
           "flame animation holds at frame two");
    step(14);
    expect(combat.emitters.size() == 1, "flame old-age lifetime test");
    step(1);
    expect(combat.emitters.empty() && combat.streams.back().age == 0, "final flame at tick 32");
    step(16);
    expect(combat.streams.size() == 1 && combat.streams.back().age == 16,
           "last flame remains registered for its final contact");
    step(1);
    expect(combat.streams.empty(), "flames clear");
    for (auto name : {"FIRE", "DARKSIDE", "THUMPER"}) {
        start(name);
        cars[0].up = {0, .8f, .6f};
        step(1);
        auto saved = combat.streams.front();
        cars[0].up = {0, 1, 0};
        cars[0].position.x += 500;
        step(1);
        expect(combat.streams.front().basis.forward == saved.basis.forward &&
                   saved.basis.forward.y != 0 && combat.streams.back().basis.forward.y == 0 &&
                   combat.streams.back().position.x == 500,
               "each segment retains the launch slope");
        auto last = combat.streams.back();
        cars[0].vitals.health = 0;
        step(1);
        expect(combat.emitters.empty(), "vehicle removal stops emitter");
        if (last.flame())
            expect(combat.streams.size() == 3 && combat.streams.back().position == last.position &&
                       combat.streams.back().step == last.step,
                   "last flame reuses the saved transform");
        else
            expect(combat.streams.size() == 2, "no new wave after vehicle removal");
    }
    s.collision.push_back(
        {{0, 0, 1}, {{{-500, 0, -140}, {500, 0, -140}, {500, 500, -140}, {-500, 500, -140}}}, 4, 0, 0});
    s.objects.emplace_back().frames[0].threshold = 1000;
    for (bool wave : {false, true}) {
        start(wave ? "THUMPER" : "FIRE");
        s.objects.front().damage = 0;
        step(1);
        expect(!s.objects.front().damage, "emission alone cannot damage scenery");
        combat.emitters.clear();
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
        combat.emitters.clear();
        step(1);
        expect(cars[1].vitals.health == 4096 && combat.streams.empty(),
               "missing destination tile consumes the stream before vehicle contact");
    }
}
