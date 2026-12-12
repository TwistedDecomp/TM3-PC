#include "game/camera.hpp"
#include "game/pickups.hpp"
#include "test.hpp"
#include <cmath>
using namespace tm3;
void testDrive() {
    Scene s;
    s.models[0].vehicle = {
        0, 16000000, 52000, 6554, {15000, 0, -23120, -16384, -14500, -12288}, {35, 35, 35, 35}, {}};
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    Face floor{{0, 1, 0},
               {{{-10000, 0, 10000}, {10000, 0, 10000}, {10000, 0, -10000}, {-10000, 0, -10000}}},
               4};
    s.collision.push_back(floor);
    Face upper = floor;
    for (auto& v : upper.vertices)
        v.y = 20;
    s.collision.push_back(upper);
    auto hit = trace(s, {0, 100, 0}, {0, -100, 0});
    expect(hit.found && std::abs(hit.fraction - 0.4f) < 0.0001f, "nearest hit");
    expect(!trace(s, {0, -50, 0}, {0, 50, 0}).found, "back face");
    expect(!trace(s, {10001, 100, 0}, {10001, -100, 0}).found, "outside face");
    Driver d;
    d.reset(s, 0);
    expect(std::abs(d.position.y - 20) < 0.01f, "spawn height");
    for (int i = 0; i < 30; i++)
        d.step(s, {0, 15});
    expect(d.position.z < -200 && d.speed > 0, "advance");
    for (int i = 0; i < 15; i++)
        d.step(s, {16, 15});
    expect(d.yaw > 0 && d.position.x > 0, "steer right");
    for (int i = 0; i < 20; i++)
        d.step(s, {0, 0, 0, true});
    expect(d.speed == 0, "brake");
    d.step(s, {0, 0, 15});
    expect(d.speed < 0, "reverse");
}

void testCamera() {
    Scene scene;
    Driver d;
    Camera c;
    c.update(scene, d, false);
    expect(c.view == View::Far && c.eye.z == 640 && c.eye.y == 270, "far chase offset");
    for (auto mode : {View::InCar, View::Close, View::Medium, View::Far}) {
        c.cycle();
        c.update(scene, d, false);
        expect(c.view == mode && c.forward.z < 0, "camera sequence");
        auto eye = c.eye;
        c.update(scene, d, true);
        expect(c.view == mode && c.forward.z > 0, "look-back preserves view");
        c.update(scene, d, false);
        expect(glm::distance(eye, c.eye) < 0.1f, "look-back release");
    }
    scene.collision.push_back(
        {{0, 0, -1}, {{{-500, 0, 300}, {-500, 600, 300}, {500, 600, 300}, {500, 0, 300}}}, 4});
    c.update(scene, d, false);
    expect(c.eye.z < 300 && c.eye.z > 0, "chase wall clearance");
    d.position.x = 3000;
    c.update(scene, d, false);
    expect(c.eye.x == 3000, "teleport resets chase");
}

void testTurbo() {
    DriveSettings settings{
        0, 16000000, 52000, 6554, {15000, 0, -23120, -16384, -14500, -12288}, {35, 35, 35, 35}, {}};
    Transmission t;
    float idle = t.step(settings, {0, 15}, 0);
    Controls turbo;
    turbo.turbo = true;
    expect(t.step(settings, turbo, 0) > idle && t.energy == 4086, "turbo torque and drain");
    for (int i = 0; i < 409; i++)
        t.step(settings, turbo, 0);
    expect(t.energy == 0 && !t.boosting && t.step(settings, turbo, 0) == 0, "empty turbo");
    Transmission cpu;
    for (int i = 0; i < 600; ++i)
        cpu.step(settings, turbo, 0, true);
    expect(cpu.boosting && cpu.energy == Transmission::capacity, "CPU turbo does not deplete");
    t.shiftInput = 0x4cc;
    t.step(settings, {}, 0);
    expect(t.gear == 3, "upshift boundary");
    t.shiftInput = 0x2cd;
    t.step(settings, {}, 0);
    expect(t.gear == 3, "hold second gear");
    t.shiftInput = 0x2cc;
    t.step(settings, {}, 0);
    expect(t.gear == 2, "downshift boundary");
    t.step(settings, {0, 0, 15}, 0);
    expect(t.gear == 0, "reverse gear");
    t.step(settings, {}, 0);
    expect(t.gear == 2, "release reverse");

    Scene s;
    s.models[0].extent = {60, 120, 140};
    s.pickupSpawns = {{{100, 60, 0}, 1}, {{500, 50, 0}, -1}};
    Pickups pickups(s);
    Driver d;
    d.transmission.energy = 0;
    d.position.x = 100 - d.collisionRadius(s) - 40;
    expect(!pickups.step(s, d), "tangent pickup spheres");
    d.position.x += 1;
    expect(pickups.step(s, d) && d.transmission.energy == Transmission::capacity, "pickup at boundary");
    for (int i = 0; i < 4; i++)
        expect(!pickups.step(s, d), "pickup cooldown");
    expect(pickups.step(s, d), "respawn");
    d.position.x = 500;
    expect(pickups.step(s, d), "one-shot pickup");
    for (int i = 0; i < 600; i++)
        expect(!pickups.step(s, d), "one-shot stays hidden");
}
