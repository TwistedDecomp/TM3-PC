#include "game/battle/projectile_contact.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include "test.hpp"

using namespace tm3;
using glm::ivec3;

void testProjectileContact() {
    Scene s;
    s.models.resize(3);
    for (auto& model : s.models)
        model.extent = {60, 120, 100};
    std::array<Driver, 3> cars;
    auto& a = cars[1];
    auto& b = cars[2];
    a.model = 1;
    b.model = 2;
    a.position.z = -200;
    b.position.x = 2000;
    auto traceShot = [&](ivec3 start, ivec3 end) {
        return traceVehicles(s, cars, 0, start, end, vectorLength(end - start) / 2);
    };
    // The positive local Z face is tested first in both directions.
    expect(traceShot({60, -60, 0}, {60, -60, 400}).point == ivec3(60, -60, 300),
           "first model face includes the edge in reverse projection");
    expect(traceShot({61, -60, 0}, {61, -60, 400}).index == -1, "one unit beyond side");
    expect(traceShot({0, -60, 400}, {0, -60, 0}).point == ivec3(0, -60, 300),
           "forward projection uses the same face");
    expect(traceShot({0, -60, 0}, {0, -60, 180}).point == ivec3(0, -60, 180),
           "inside endpoint after a missed first face");
    expect(traceShot({0, -60, 220}, {0, -60, 180}).point == ivec3(0, -60, 220),
           "inside start takes precedence over inside end");
    expect(traceShot({-200, -60, 200}, {200, -60, 200}).point == ivec3(-60, -60, 200),
           "negative X face before positive X");
    expect(traceShot({0, 100, 200}, {0, -200, 200}).point == ivec3(0, -120, 200), "roof before floor");
    expect(traceVehicles(s, cars, 0, {0, -60, 0}, {0, -60, 110}, 0).index == -1,
           "head midpoint outside grid sphere rejects a crossing segment");
    a.yaw = glm::radians(90.f);
    expect(traceShot({230, -60, 200}, {-10, -60, 200}).point == ivec3(100, -60, 200),
           "rotated vehicle hit returns to world coordinates");
    a.yaw = 0;
    a.up = {0, .8f, .6f};
    s.models[1].mounts[0] = {-40, 60, -55};
    expect(mountPosition(s.models[1], a, Mount::Left) == vec3(-40, 82, -207),
           "mount signed shift on a slope");
    a.up = {0, 1, 0};

    // A translated scene makes the local/world comparison observable.
    a.position.z = -2300;
    b.position = {0, 0, -2150};
    expect(traceShot({0, -60, 2000}, {0, -60, 2450}).index == 1,
           "saved world contact beats the next local candidate");
    a.position.z += 2000;
    b.position.z += 2000;
    expect(traceShot({0, -60, 0}, {0, -60, 450}).index == 2,
           "closer local candidate replaces the saved contact");
    b.vitals.health = 0;

    s.objects.resize(1);
    s.objects[0].frames[0].threshold = 20;
    s.collision.push_back({{0, 0, 1},
                           {{{-100, 0, -144}, {100, 0, -144}, {100, 120, -144}, {-100, 120, -144}}},
                           4,
                           0,
                           0,
                           0});
    a.yaw = glm::radians(180.f);
    for (int z : {-245, -244, -243}) {
        s.objects[0].reset();
        a.position.z = float(z);
        Combat c;
        c.shots.push_back({{0, 60, 0}, {0, 0, -6144}, {}, 0, -1, -1, 0, 360, 10, 0, 0, -1});
        for (int i = 0; i < 3; ++i)
            c.update(s, cars);
        expect(c.shots.at(0).position.z == -144 && !s.objects[0].damage && a.vitals.health == 4096,
               "terrain clips the segment before damage");
        a.position.x = 500;
        c.update(s, cars);
        expect(c.shots.empty() && s.objects[0].damage == (z == -243 ? 0 : 20) &&
                   a.vitals.health == (z == -243 ? 4086 : 4096),
               "terrain wins equal distance and the recorded hit survives target movement");
        a.position.x = 0;
    }

    s.missingTiles.set(33 * 64 + 32);
    for (int variant : {-1, 15}) {
        Combat c;
        c.shots.push_back({{0, 60, -990}, {0, 0, -6144}, {}, 0, -1, -1, 0, 360, 10, 0, 0, variant});
        for (int i = 0; i < 2; ++i)
            c.update(s, cars);
        const auto& shot = c.shots.at(0);
        if (variant == 15)
            expect(!shot.pending() && shot.position.z == -1194, "Spectre ignores missing map tiles");
        else
            expect(shot.pendingTerrain.found && shot.pendingTerrain.surface == 7 &&
                       shot.position.z == -990,
                   "missing tile stops a bullet at its last endpoint");
    }
}
