#include "game/battle/combat.hpp"
#include "game/battle/projectiles.hpp"
#include "game/battle/vehicle_frame.hpp"
#include "test.hpp"

using namespace tm3;
void testLauncher() {
    Scene s;
    auto& model = s.models.front();
    // Uneven masses produce scales 261247 and 168032. Opposite half-step
    // products round toward positive infinity in the original Y-down axes.
    Driver struck;
    model.vehicle.wheelMass = 137;
    model.vehicle.bodyMass = 213;
    contactImpulse(model, struck, {32, 32, -1780});
    auto velocity = [&](int corner) {
        return consoleVector(struck.velocity * 4096.f) + struck.response.points[corner].velocity;
    };
    expect(velocity(0) == glm::ivec3(130624, -130623, 7265932) &&
               velocity(7) == glm::ivec3(84016, -84016, 4673390),
           "round signed wheel and body impacts independently");
    struck = {};
    struck.pendingImpulse = {-3391.f / 4096.f, 0, 600};
    applyPendingImpulse(model, struck);
    applyPendingImpulse(model, struck);
    expect(velocity(3) == glm::ivec3(-3379, 0, -2449191) &&
               velocity(4) == glm::ivec3(-2174, 0, -1575300),
           "apply fractional volley recoil exactly once");
    model.vehicle = {};
    model.bounds = {{-60, 0, -100}, {100, 120, 90}};
    model.extent = {100, 120, 100};
    model.vehicle.widthAdjustment = 2048;
    model.vehicle.lowerBoundScale = 1024;
    auto points = upperContacts(model, false);
    expect(points[0] == glm::ivec3(-45, -30, 100) && points[1] == glm::ivec3(75, -30, 100),
           "gun contact order and adjusted bounds");
    std::array<Driver, 1> cars;
    auto& d = cars[0];
    d.velocity.z = -1000;
    d.frontMotion[0].z = 200 * 4096;
    d.frontMotion[1].z = -100 * 4096;
    Combat c;
    c.fire(s, cars, 0, {.primary = true});
    c.fire(s, cars, 0, {});
    c.fire(s, cars, 0, {.primary = true});
    expect(c.shots.at(0).velocity.z == -7344 && c.shots.at(1).velocity.z == -7044,
           "alternating guns use contacts 7 and 6 separately");
    launch(c, s, d, Power, 2, -1, false);
    expect(c.shots.back().velocity.z == -7050, "missile averages the two contacts before recoil");
    launch(c, s, d, Power, 2, -1, true);
    expect(c.shots.back().velocity.z == 4950, "rear velocity projected onto reversed axis");
    d.frontMotion = {};
    d.velocity = {.45f, 0, -.45f};
    expect(projectedSpeed(d, {2896, 0, 2896}) == 1, "keep fractions through the velocity projection");
    d.velocity = {0, 0, -6200};
    launch(c, s, d, Power, 2, -1, true);
    expect(c.shots.back().velocity.z == -200, "launcher can outrun a rear shot");
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    s.collision.push_back(
        {{0, 1, 0}, {{{-2000, 0, 2000}, {2000, 0, 2000}, {2000, 0, -2000}, {-2000, 0, -2000}}}, 4});
    d.reset(s, 0);
    d.speed = 1200;
    d.velocity.z = -1200;
    d.step(s, {.steer = 16, .throttle = 15});
    auto axis = VehicleFrame(d).forward;
    int left = projectedSpeed(d, axis, Mount::Left), right = projectedSpeed(d, axis, Mount::Right);
    expect(left > projectedSpeed(d, axis) && projectedSpeed(d, axis) > right,
           "outside contact moves faster in a right turn");
    d.reset(s, 0);
    expect(projectedSpeed(d, axis, Mount::Left) == 0, "respawn clears corner motion");
}
