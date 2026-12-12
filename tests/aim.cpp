#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "test.hpp"
using namespace tm3;

void testAim() {
    expect(normalizeQ12({0, 0, 0}) == glm::ivec3(0), "zero aim vector");
    expect(normalizeQ12({3, -4, 0}) == glm::ivec3(2457, -3276, 0), "short direction scale");
    expect(normalizeQ12({32768, 0, 0}) == glm::ivec3(-4096, 0, 0), "signed input registers");
    Scene scene;
    scene.models.resize(3);
    for (auto& m : scene.models)
        m.extent = {60, 120, 100};
    std::array<Driver, 3> cars;
    auto& player = cars[0];
    auto& a = cars[1];
    auto& b = cars[2];
    a.model = 1;
    b.model = 2;
    auto lock = [&](bool rear = false) { return selectTarget(scene, cars, 0, rear); };

    a.position = {100, 0, -1000};
    b.position = {0, 0, -1540};
    expect(lock() == 2, "level aim favors alignment");
    player.up = {0, .8f, .6f};
    expect(lock() == 1, "pitch reduces horizontal alignment weight");
    player.up = {0, 1, 0};
    scene.models[2].extent.y = 500;
    expect(lock() == 1, "tall target pivot changes alignment");
    scene.models[2].extent.y = 120;
    b.position = a.position;
    expect(lock() == 2, "tie goes to later roster entry");
    a.position = {0, 0, 900};
    b.invisible = 200;
    expect(lock() == 2 && lock(true) == 1, "mirrored rear aim and player visibility rules");
    Combat combat;
    player.inventory.selected = Fire;
    combat.fire(scene, cars, 0, {.lookBack = true, .secondary = true});
    expect(combat.shots.size() == 1 && combat.shots.front().target == 1 &&
               combat.shots.front().velocity.z > 0,
           "rear shot follows rear lock");
    combat.freeze(scene, cars, 0);
    expect(combat.shots.back().target == 2, "command freeze uses forward lock");
    b.position = {0, 0, 1200};
    expect(lock() == 1, "rear fallback uses magnitude of signed weight plus range");
    a.vitals.health = 0;
    expect(lock() == 2, "destroyed vehicle leaves target list");
    b.vitals.health = 0;
    expect(lock() == -1, "no live targets");
}
