#include "game/battle/match.hpp"
#include "test.hpp"
#include <cmath>
using namespace tm3;
namespace {
void testSlope(int slope, int ticks, vec3 landing) {
    // First drop after splitting on tick ten. Tilt the road about both
    // axes and keep the point (0, 0, -2048) fixed.
    Scene scene;
    auto vertex = [slope](int x, int z) {
        return worldVector({x, slope * (x + 2 * (z - 2048)) / 4, z});
    };
    auto normal = glm::normalize(worldVector({slope, -4, 2 * slope}));
    scene.collision.push_back(
        {normal,
         {{vertex(-8192, -8192), vertex(8192, -8192), vertex(8192, 8192), vertex(-8192, 8192)}},
         4});
    Combat combat;
    combat.shots.push_back({{0, 467, -2087}, {385, 1589, -1416}, {}, 0, -1, Rain, 0, 240, 0, 0, 0, -5});
    for (int i = 1; i <= ticks * 2; ++i) {
        combat.beginFrame();
        combat.update(scene, {});
        if (i < ticks * 2)
            expect(combat.fires.empty(), "Rain drop has not reached the bank");
    }
    expect(combat.shots.empty() && combat.fires.size() == 1 && combat.fires.front().position == landing,
           "Rain ignition tick and endpoint on a bank");
}
} // namespace

void testRain() {
    testSlope(-1, 16, {192, 435, -2839});
    testSlope(0, 22, {264, -64, -3121});
    testSlope(1, 28, {336, -828, -3403});
    Scene s;
    auto& model = s.models.front();
    model.extent = {60, 120, 110};
    model.mounts = {{{-40, 80, -55}, {40, 80, -55}, {0, 75, -140}}};
    s.collision.push_back(
        {{0, 1, 0},
         {{{-20000, 0, 20000}, {20000, 0, 20000}, {20000, 0, -20000}, {-20000, 0, -20000}}},
         4});
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    s.effects[2].resize(10);
    s.effects[0].resize(14);
    Combat combat;
    std::array<Driver, 2> drivers;
    auto& car = drivers[0];
    auto& other = drivers[1];
    other.position = {800, 0, -1600};
    auto prepare = [&] {
        combat = {};
        car = Driver{};
        car.inventory.selected = Rain;
        car.inventory.ammo[Rain] = 2;
    };
    auto step = [&](bool fire) {
        combat.beginFrame();
        Controls input;
        input.secondary = fire;
        combat.fire(s, drivers, 0, input);
        combat.update(s, drivers);
    };

    prepare();
    step(true);
    expect(car.velocity.z > 0 && combat.sounds.front().pitch == 880, "Rain launch and recoil");
    step(true);
    expect(combat.shots[0].position == vec3(0, 148, -326) &&
               combat.shots[0].contactCenter == vec3(0, 111, -233),
           "Rain mount, first console step and launch sound midpoint");
    for (int i = 2; i < 20; i++)
        step(true);
    auto shot = combat.shots.front();
    expect(shot.position == vec3(0, 467, -2087) && shot.velocity == vec3(0, 419, -5991) &&
               shot.target == -1 && combat.particles.size() == 10,
           "Rain climbs and levels without homing");
    expect(car.inventory.cooldown() == 60 && car.inventory.ammo[Rain] == 2,
           "Rain held until detonation");
    step(false);
    step(true);
    expect(combat.shots.size() == 6 && car.inventory.ammo[Rain] == 1 && car.inventory.cooldown() == 60,
           "Rain fan consumes one round");
    expect(combat.shots.front().position == shot.position &&
               combat.sounds.at(0).position == shot.position,
           "Rain splits at the last full step when fired between ticks");
    for (auto& drop : combat.shots)
        expect(drop.velocity.y > 1500 && drop.damage == 0 && !drop.detonable(), "Rain falling effects");
    // Tick ten, forward projection divided by eight and six 682-unit turns.
    constexpr vec3 spread[] = {{385, 1589, -1416}, {-383, 1589, -1417}, {-768, 1589, -753},
                               {-387, 1589, -87},  {381, 1589, -84},    {768, 1589, -746}};
    for (size_t i = 0; i < std::size(spread); ++i)
        expect(combat.shots[i].velocity == spread[i], "Rain fan velocity");
    auto start = combat.shots[0].velocity;
    auto initialAxis = combat.shots[0].frame.forward;
    expect(initialAxis.y < 0 && initialAxis.x > 0, "Rain drop faces its launch velocity");
    other.position = combat.shots[0].position;
    step(false);
    expect(combat.shots.at(0).frame.forward == initialAxis, "Rain holds its axis on the half step");
    step(false);
    expect(combat.shots.at(0).frame.forward.y > initialAxis.y, "Rain tilts with gravity on full steps");
    expect(combat.shots.size() == 6 && combat.shots[0].velocity.y == start.y - 222 &&
               other.vitals.health == other.vitals.maximum,
           "Rain falls through vehicles");
    for (int i = 0; i < 60; i++)
        step(false);
    expect(combat.fires.size() == 6 && combat.shots.empty(), "Rain creates six ground fires");
    Match match(s);
    auto& player = match.drivers[0];
    auto patch = combat.fires[0];
    patch.age = 0;
    match.combat.fires.push_back(patch);
    player.position = patch.position;
    for (int i = 0; i < 2; ++i)
        match.step(s, {});
    expect(!player.burnTicks, "new ground fire must join the collision grid first");
    match.step(s, {});
    expect(player.burnTicks == 121 && player.vitals.health == player.vitals.maximum,
           "contact precedes vehicle movement and damage");
    match.step(s, {});
    auto burning = player.burnVoice;
    expect(player.burnTicks == 120 && burning && burning != patch.voice &&
               player.vitals.health == player.vitals.maximum - 5,
           "ground fire ignites on contact and damages once");
    for (int i = 0; i < 60; ++i)
        match.step(s, {});
    expect(player.vitals.health == player.vitals.maximum - 155 && player.burnTicks == 120 &&
               player.burnVoice == burning,
           "continued Rain contact refreshes the flame without cancelling burn damage");
    player.position = {0, 0, 0};
    match.step(s, {});
    match.step(s, {});
    expect(player.vitals.health == player.vitals.maximum - 160, "burn damage per console tick");
    Controls turbo;
    turbo.turbo = true;
    match.step(s, turbo);
    expect(!player.burnVoice && match.combat.sounds.back().voice == burning &&
               !match.combat.sounds.back().pitch,
           "turbo releases the vehicle fire sound");
    expect(!player.burnTicks && match.combat.particles.at(0).sequence == 2 &&
               match.combat.particles[0].size == 200 &&
               match.combat.particles[0].position == glm::round(player.bodyOrigin()),
           "turbo extinguishes fire with smoke at the vehicle origin");
    match.restart(s);
    expect(match.combat.fires.empty(), "restart clears fire");
    int stops = 0;
    for (int i = 0; i < 480; i++) {
        step(false);
        for (const auto& event : combat.sounds)
            if (event.sample == 10 && event.voice && !event.pitch)
                ++stops;
    }
    expect(combat.fires.empty() && stops == 6, "all six Rain fires release their sounds");

    prepare();
    other.position = {0, 70, -400};
    for (int i = 0; i < 5; i++)
        step(i == 0);
    expect(other.vitals.health == other.vitals.maximum - 200 && combat.shots.size() == 6,
           "Rain direct impact and split");

    prepare();
    other.position = {1000, 0, -400};
    for (int i = 0; i < 121; i++)
        step(i == 0);
    expect(combat.active(0, Rain), "Rain lifetime includes final tick");
    step(false);
    expect(!combat.active(0, Rain) && combat.shots.size() == 6 && car.inventory.ammo[Rain] == 1,
           "Rain splits on expiry");
    prepare();
    s.objects.resize(1);
    s.objects[0].frames[0].threshold = 800;
    s.collision.front().entry = 0;
    combat.shots.push_back({{0, 20, 0}, {1024, -2048, -512}, {}, 0, -1, Rain, 0, 240, 0, 0, 0, -5});
    step(false);
    expect(!s.objects[0].damage && combat.fires.empty(), "Rain waits for the full movement step");
    step(false);
    constexpr vec3 end{34, -48, -17};
    expect(s.objects[0].damage == 800 && s.objects[0].destroyed() && combat.shots.empty() &&
               combat.fires.at(0).position == end && combat.sounds.back().position == end,
           "Rain damages scenery and starts fire at the step endpoint");
    expect(combat.particles.at(0).size == 500 && combat.particles[0].position == end &&
               combat.particles.at(1).position == end && combat.particles[1].size == 800 &&
               combat.particles[1].step.y == 11.5f,
           "Rain impact burst rises from the endpoint");

    prepare();
    Controls rear;
    rear.secondary = rear.lookBack = true;
    combat.fire(s, drivers, 0, rear);
    expect(car.velocity == vec3{} && combat.shots[0].velocity.z > 0 && combat.shots[0].velocity.y > 0,
           "rear Rain retains lift and skips recoil");

    prepare();
    s.missingTiles.set(33 * 64 + 32);
    combat.shots.push_back({{0, 220, -1010}, {1024, -2048, -512}, {}, 0, -1, Rain, 0, 240, 0, 0, 0, -5});
    step(false);
    step(false);
    expect(combat.shots.empty() && combat.fires.at(0).position == vec3(34, 152, -1027),
           "Rain ignites at the full step endpoint even on a missing tile");
}
