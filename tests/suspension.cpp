#include "game/drive.hpp"
#include "test.hpp"
#include <cmath>
using namespace tm3;

namespace {
Face road(float left, float right, float near, float far, float bottom, float top) {
    return {glm::normalize(vec3(0, near - far, top - bottom)),
            {{{left, bottom, near}, {right, bottom, near}, {right, top, far}, {left, top, far}}},
            4};
}
} // namespace

void testSuspension() {
    Scene scene;
    scene.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    scene.collision.push_back(road(-1000, 1000, 1000, -1000, 0, 0));
    Driver car;
    car.reset(scene, 0);
    expect(car.suspension.grounded == 4, "four wheel contact");
    for (int i = 0; i < 180; i++)
        car.step(scene, {});
    auto rest = car.position.y;
    expect(rest >= -12 && rest < 0 && std::abs(rest + car.suspension.offset[0]) < 0.1f,
           "spring settles with wheel on floor");
    Controls held;
    held.jump = true;
    car.step(scene, held);
    expect(car.specialEnergy == 3697 && !car.suspension.grounded, "jump consumes energy once");
    float apex = 0;
    for (int i = 0; i < 200; i++) {
        held.jump = i != 10;
        held.steer = i < 40 ? 16 : 0;
        car.step(scene, held);
        apex = std::max(apex, car.position.y);
    }
    expect(apex > 350 && apex < 435 && car.specialEnergy == 3897, "jump trajectory and recharge");
    expect(car.suspension.grounded == 4 && std::abs(car.position.y - rest) < 0.1f, "lands and settles");
    scene.collision[0].surface = 6;
    car.reset(scene, 0);
    expect(car.suspension.grip == 1.5f && car.suspension.slidingGrip == 0.5f, "ice coefficients");
    scene.collision[0].surface = 7;
    car.reset(scene, 0);
    car.step(scene, {});
    expect(car.fallen, "fatal surface");
    scene.collision[0] = road(-1000, 1000, 1000, -10, 0, 0);
    car.reset(scene, 0);
    expect(car.suspension.grounded == 2, "axle over edge");
    car.step(scene, held);
    expect(car.specialEnergy == Driver::energyLimit, "no jump with only two wheels grounded");

    scene.collision[0] = road(-1000, 1000, 1000, -1000, -500, 500);
    car.reset(scene, 0);
    car.velocity = {0, 950, -1900};
    car.speed = 1900;
    for (int i = 0; i < 50; i++)
        car.step(scene, {});
    expect(!car.suspension.grounded && car.position.y > 510, "carry momentum off a ramp");

    scene.collision[0] = road(-1000, 1000, 1000, -1000, -950, 950);
    car = Driver{};
    car.position = {0, 40, 0};
    car.velocity = {0, -2400, 0};
    for (int i = 0; i < 30; ++i) {
        car.step(scene, {});
        // Compare with the incline at the new Z, including after sliding.
        float height = -.95f * car.position.z;
        expect(car.position.y >= height - 12.01f, "hard landing stays above the bank");
    }
    expect(car.position.z > 0 && car.position.z < 1000 && car.velocity.z > 0 &&
               std::abs(car.position.y + .95f * car.position.z + 12) < .01f,
           "unsupported chassis slides downhill without sinking or hovering");

    // A fast approach to a sharp bank can leave the front probes below
    // the road while the back axle still has support on the flat.
    scene.collision[0] = road(-1000, 1000, 1000, 0, 0, 0);
    scene.collision.push_back(road(-1000, 1000, 0, -1000, 0, 1000));
    car = {};
    car.position = {0, -7, 60};
    car.velocity = {0, 0, -6000};
    car.step(scene, {});
    expect(car.suspension.grounded == 2 && car.velocity.y > 2500 &&
               glm::length(car.velocity) < 6000 && car.velocity.z < -2500,
           "bank redirects a high speed impact without adding energy");
    scene.collision.resize(1);

    // An uphill wheel can compress enough to carry the roof through a
    // barrier even when the initial chassis movement clears it.
    scene.collision[0] = road(-1000, 1000, 1000, -1000, -500, 500);
    scene.collision.push_back(
        {{0, -1, 0}, {{{-500, 60, -500}, {500, 60, -500}, {500, 60, 500}, {-500, 60, 500}}}, 4});
    car = {};
    car.velocity = {0, 0, -300};
    car.step(scene, {});
    expect(car.position.y + 48 <= 60 && car.velocity.z >= -.001f, "spring lift respects tunnel roof");
    scene.collision.resize(1);
    scene.collision[0] = road(-1000, 1000, 1000, -1000, 0, 0);
    scene.collision.push_back(
        {{0, 0, 1},
         {{{-1000, -100, -150}, {1000, -100, -150}, {1000, 500, -150}, {-1000, 500, -150}}},
         4});
    car.reset(scene, 0);
    car.velocity = {600, 0, -6100};
    car.speed = 6100;
    car.step(scene, {});
    expect(car.position.z >= -66.01f && car.velocity.z == 0 && car.velocity.x > 0, "slide along wall");
}
