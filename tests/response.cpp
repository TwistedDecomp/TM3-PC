#include "game/battle/combat.hpp"
#include "game/battle/flight.hpp"
#include "game/battle/vehicle_frame.hpp"
#include "test.hpp"

using namespace tm3;

void testResponse() {
    Scene scene;
    auto& car = scene.models[0];
    car.extent = {70, 120, 143};
    car.mounts[2] = {0, 75, -140};
    Driver d;
    auto& response = d.response;
    // The low bit of a strong upward blast can be lost in a float.
    contactImpulseQ12(car, d, {6400216, -17163117, -2083454});
    expect(consoleVector(d.velocity * 4096.f).y == -12204697,
           "ring impulse stays in Q12 through contact mass scaling");
    d = {};
    // A Power hit on a level car sends the lighter body forward twice as
    // fast as the wheels. The next launch reads the upper contact velocity.
    contactImpulse(car, d, {0, 0, -1780});
    auto speed = consoleVector(d.velocity * 4096.f);
    for (int i = 0; i < 8; ++i)
        expect(speed.z + response.points[i].velocity.z == (i < 4 ? 3888410 : 7776820),
               "eight contacts retain the rounded mass responses");
    response.advance(car);
    expect(response.points[7].offset.z == 43204 && response.points[7].springStep == glm::ivec3{},
           "half step interpolates without a second spring update");
    response.advance(car);
    expect(response.points[7].offset.z == 86408 && projectedSpeed(d, {0, 0, 4096}) == 1899 &&
               mountPosition(car, d, Mount::Center) == vec3(0, 75, -161),
           "the next launch inherits the upper face velocity and displacement");
    expect(response.points[7].springStep == glm::ivec3(666095, 1105618, -4272373),
           "first suspension and diagonal spring correction");
    response.advance(car);
    response.advance(car);
    expect(VehicleFrame(d).forward == glm::ivec3(0, 249, 4088) &&
               mountPosition(car, d, Mount::Center) == vec3(0, 67, -145) &&
               response.wheelTravel(1) > 4 && response.wheelTravel(3) < 0,
           "the front and rear suspension react in opposite directions");

    d = {};
    contactImpulse(car, d, {1780, 0, 0});
    for (int i = 0; i < 4; ++i)
        response.advance(car);
    expect(projectedSpeed(d, {0, 0, 4096}, Mount::Left) == 99 &&
               projectedSpeed(d, {0, 0, 4096}, Mount::Right) == -171,
           "side impact changes the two front launch speeds independently");

    // Rear placement reads the two deformed contacts independently.
    scene.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    d = {};
    response.active = true;
    response.points[4].offset.x = 5 * 4096;
    response.points[5].offset.x = 13 * 4096;
    Combat combat;
    d.inventory.ammo[Remote] = 1;
    d.inventory.selected = Remote;
    combat.fire(scene, {&d, 1}, 0, {.secondary = true});
    expect(combat.shots.front().position == vec3(9, 4, 143),
           "remote uses the midpoint of rear contacts four and five");

    d = {};
    d.yaw = glm::radians(90.f);
    contactImpulse(car, d, {1780, 0, 0});
    expect(projectedSpeed(d, {4096, 0, 0}) == 1899, "contact velocity follows the chassis rotation");
    for (int i = 0; i < 600; ++i) {
        if (i < 150 && i % 12 == 0)
            contactImpulse(car, d, {180, 360, -240});
        response.advance(car, {true, true, true, true});
    }
    expect(!response.active && d.bodyOrigin() == d.position && d.bodyBasis() == d.chassisBasis(),
           "grounded contacts settle without residual rotation or translation");
    d = {};
    contactImpulse(car, d, {0, 1800, 0});
    auto airborne = response;
    airborne.advance(car);
    response.advance(car, {true, true, false, false});
    expect(response.points[0].velocity.y == 0 && response.points[1].velocity.y == 0 &&
               response.points[2].velocity == airborne.points[2].velocity &&
               response.points[3].velocity == airborne.points[3].velocity &&
               airborne.points[0].velocity.y > 0,
           "only supported wheels lose their inward motion");
    scene.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    d.reset(scene, 0);
    expect(!d.response.active && d.bodyOrigin() == d.position && d.velocity == vec3{},
           "respawn clears the contact response");
    car.vehicle.bodyMass = car.vehicle.wheelMass;
    contactImpulse(car, d, {0, 1800, 0});
    expect(!response.active && d.velocity.y > 0, "equal masses translate together");
}
