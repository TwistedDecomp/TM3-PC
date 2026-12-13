#include "game/battle/projectiles.hpp"
#include "render/effects.hpp"
#include "render/projectiles.hpp"
#include "render/specials.hpp"
#include "test.hpp"

using namespace tm3;
namespace {
void testGunEffects() {
    Scene scene;
    auto& car = scene.models[0];
    car.extent = {60, 120, 100};
    car.mounts[0] = {-40, 60, -55};
    car.mounts[1] = {40, 60, -55};
    scene.spawns.push_back({{}, {0, 0, -1}});
    scene.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    scene.collision.push_back(
        {{0, 0, 1}, {{{-100, 0, -144}, {100, 0, -144}, {100, 120, -144}, {-100, 120, -144}}}, 4});
    scene.effectSprites[6].push_back({{}, 106});
    scene.effectSizes[6] = {167, 103};
    Match match(scene);
    auto& driver = match.drivers.front();
    driver = {};
    auto& combat = match.combat;
    Mesh mesh;
    Camera camera;
    camera.eye.z = 100;
    auto step = [&](bool trigger) {
        Controls input;
        input.primary = trigger;
        combat.beginFrame();
        combat.fire(scene, match.drivers, 0, input);
        combat.update(scene, match.drivers);
        return buildEffects(mesh, scene, match, camera);
    };
    auto ranges = step(true);
    expect(!ranges.opaqueEnd && mesh.size() == 6 && mesh.front().texture == 106 &&
               mesh.front().position == vec3(-60, 72, -55),
           "first half tick draws the left flash without a backward tracer");
    driver.position.x = 100;
    ranges = step(false);
    expect(ranges.opaqueEnd == 6 && mesh.size() == 12 && mesh[6].position == vec3(-60, 72, -55),
           "flash keeps the launch position during motion and release");
    expect((mesh[0].position + mesh[2].position) * .5f == car.mounts[0] &&
               (mesh[1].position + mesh[4].position) * .5f == vec3(-40, 60, -144) &&
               mesh[0].color == vec3(1, 0, 0) && mesh[1].color == vec3(1, 1, 0),
           "the clipped line starts at the muzzle and ends yellow at the wall");
    auto pixelWidth = [&](int first, int second) {
        float z = camera.eye.z - mesh[first].position.z;
        float span = 2 * z * std::tan(glm::radians(Camera::verticalFov * .5f));
        return glm::distance(mesh[first].position, mesh[second].position) * 240.f / span;
    };
    expect(std::abs(pixelWidth(0, 2) - 1) < .001f && std::abs(pixelWidth(1, 4) - 1) < .001f,
           "one original pixel wide at both depths");
    auto front = camera;
    front.eye.z = -600;
    front.forward.z = 1;
    buildEffects(mesh, scene, match, front);
    auto center = (mesh.at(6).position + mesh.at(10).position) * .5f - front.eye;
    expect(std::abs(center.z - 208) < .001f &&
               glm::distance(center / center.z, (car.mounts[0] - front.eye) / 545.f) < .0001f,
           "front flash uses the vehicle depth bucket while preserving its projection");
    camera.view = View::InCar;
    buildEffects(mesh, scene, match, camera);
    expect(mesh.size() == 6, "cockpit view hides the driver's muzzle flash");
    camera.view = View::Far;
    ranges = step(false);
    expect(!driver.muzzleFlash && mesh.size() == 6 && ranges.opaqueEnd == 6,
           "the flash expires after one tick and the pending segment persists");
    step(true);
    expect(driver.muzzleFlash == vec3(140, 60, -55), "a new press uses the shifted right mount");
    camera.eye = {};
    Shot line{};
    line.age = 2;
    line.lineStart = {0, 0, -200};
    line.lineEnd = {0, 0, 10};
    mesh.clear();
    drawBulletLine(mesh, line, camera);
    expect(mesh.empty(), "projected line drops a segment with an endpoint behind the camera");
    line.lineEnd.z = -400;
    drawBulletLine(mesh, line, camera);
    expect(mesh.size() == 6 && glm::length(glm::cross(mesh[1].position - mesh[0].position,
                                                      mesh[2].position - mesh[0].position)) > 0,
           "head-on tracer still covers a pixel");
}
} // namespace

void testProjectileRender() {
    testGunEffects();
    Scene s;
    s.models.front().extent = {60, 120, 100};
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    Match match(s);
    Mesh mesh;
    Camera camera;
    auto& combat = match.combat;
    launch(combat, s, match.drivers[0], Fire, 0, -1, false);
    auto& shot = combat.shots.front();
    auto& trail = shot.trail;
    expect(trail.index == 7 && trail.colorStep == glm::ivec3(31, 31, 4),
           "Fire initializes integer color steps at the end of the ring");
    shot.frame.face({2048, -2048, 2896});
    expect(shot.frame.forward == glm::ivec3(2052, -2052, 2901) &&
               shot.frame.down == glm::ivec3(1184, 3551, 1673) &&
               shot.frame.right == glm::ivec3(3353, -1, -2373),
           "oblique projectile orientation uses two signed Q12 cross products");
    trail.sample({}, shot.frame);
    const auto& section = trail.points.front();
    expect(trail.index == 0 && section.left == vec3(-14, -5, 2) && section.top == vec3(-3, -13, 3) &&
               section.right == vec3(3, -5, 13),
           "ribbon points use the transformed local offsets");
    trail.sample({0, 0, -100}, shot.frame);
    expect(trail.index == 0 && section.top.z == -97, "second tick replaces the head sample");
    trail.sample({0, 0, -200}, shot.frame);
    expect(trail.index == 1, "next pair advances one sample");
    drawTrail(mesh, trail);
    expect(mesh.size() == 84 && mesh.front().color == vec3{} &&
               mesh.at(73).position == trail.points[1].top &&
               mesh.at(77).position == trail.points[1].right &&
               glm::distance(mesh.back().color * 255.f, vec3(217, 217, 28)) < .001f,
           "seven pairs of quads reach seven integer color steps");
    shot = {};

    s.effects[3] = {{{}, 31}, {{}, 32}};
    shot.variant = -5;
    shot.frame.faceDrop({512, -1367, 0});
    expect(shot.frame.right == glm::ivec3(0, 0, -4107) &&
               shot.frame.down == glm::ivec3(3839, 1436, 0),
           "Rain plane across an eastbound drop");
    shot.frame.faceDrop({0, -1367, -512});
    expect(shot.frame.right == glm::ivec3(-4098, 0, 0) &&
               shot.frame.down == glm::ivec3(0, 1436, -3837),
           "Rain plane follows negative Z without retaining the previous side");
    shot.frame.faceDrop({0, -1367, 0});
    expect(shot.frame.right == glm::ivec3{} && shot.frame.down == glm::ivec3{} &&
               shot.frame.forward == glm::ivec3(0, -4097, 0),
           "vertical Rain drop has no horizontal width");
    shot = {};
    shot.variant = 4;
    shot.age = 5;
    shot.frame.face({4096, 0, 0});
    mesh.clear();
    drawProjectileFlame(mesh, s, shot, vec3(1));
    expect(mesh.size() == 12 && mesh[0].position == vec3(-400, 0, -70) &&
               mesh[6].position == vec3(-400, -70, 0) && mesh[11].position == vec3(0, 70, 0) &&
               mesh.front().texture == 31,
           "Napalm crossed planes use projectile rotation and the first two full ticks");
    shot.age = 6;
    shot.variant = -5;
    mesh.clear();
    drawProjectileFlame(mesh, s, shot, vec3(1));
    expect(mesh.size() == 6 && mesh.front().texture == 32, "Rain uses one animated plane");
    shot.variant = 3;
    mesh.clear();
    drawProjectileFlame(mesh, s, shot, {0, 0, 1.25f});
    expect(mesh.size() == 12 && mesh.front().texture == 31 && mesh.front().color.b == 1.25f,
           "Freeze keeps the first crossed texture");
    shot = {};
    shot.position = {0, 200, 0};
    shot.frame.face({0, 0, 4096});
    shot.slot = Rain;
    shot.variant = 7;
    auto ranges = buildEffects(mesh, s, match, camera);
    auto corner = [&](int i) { return mesh.at(ranges.opaqueEnd + i).position; };
    expect(ranges.shadowEnd == ranges.opaqueEnd + 6 && corner(0) == vec3(-50, 4, 90) &&
               corner(1) == vec3(50, 4, 90) && corner(2) == vec3(-4, 4, -90) &&
               corner(5) == vec3(4, 4, -90),
           "Rain shadow tapers toward the nose");
    shot.slot = Special;
    shot.variant = 16;
    ranges = buildEffects(mesh, s, match, camera);
    expect(ranges.shadowEnd == ranges.opaqueEnd + 6 && corner(0) == vec3(-64, 4, 64) &&
               corner(5) == vec3(64, 4, -64),
           "Sweet Tooth head casts a square shadow independently of the car model");
    shot.position.x = 450;
    ranges = buildEffects(mesh, s, match, camera);
    expect(ranges.shadowEnd == ranges.opaqueEnd, "skip incomplete shadow at a ledge");
    shot.position.x = 0;
    shot.slot = Power;
    shot.variant = 2;
    ranges = buildEffects(mesh, s, match, camera);
    expect(ranges.shadowEnd == ranges.opaqueEnd, "Power has no projected shadow");

    // An oblique basis distinguishes left multiplication from local spin.
    // Use the model's negative Z axis to read out the rotated forward column.
    s.effectModels[3].push_back({{0, 0, -4096}, {}, {}, 0});
    s.effectModels[6] = s.effectModels[3];
    shot = {};
    shot.slot = Special;
    shot.age = 3;
    shot.frame.right = {0, 0, -4096};
    shot.frame.forward = {4096, 0, 0};
    shot.trail.count = 8;
    for (int variant : {17, 22, 21}) {
        shot.variant = variant;
        mesh.clear();
        drawProjectile(mesh, s, shot);
        expect(mesh.front().position == (variant == 21 ? vec3(4017, 0, 799) : vec3(4017, 306, 739)) &&
                   shot.frame.forward == glm::ivec3(4096, 0, 0),
               "render spin uses integer Y then X rotation without changing guidance");
        if (variant != 21) {
            combat.fading = {shot};
            buildEffects(mesh, s, match, camera);
            expect(mesh.size() == 1, "tumbling models hide both live and fading ribbons");
        }
    }

    combat.specials.push_back({Effect::Blast, -1, {}, 40});
    combat.specials.back().radius = 2048;
    mesh.clear();
    drawSpecials(mesh, s, match, camera);
    expect(mesh.size() == 32 * 6 && mesh[1].position == vec3(2009, 0, 399) &&
               mesh[2].position == vec3(512, 32, 0) && mesh[31 * 6 + 1].position == mesh[0].position,
           "ring rounds negative sine before reversing Z and closes all 32 segments");
    combat.specials.clear();
    auto& driver = match.drivers.front();
    s.models[0].name = "AXEL";
    driver.position = {1.4f, 2.6f, 3.1f};
    driver.response.active = true;
    driver.response.origin = {5, -2, 1};
    driver.response.basis = glm::mat3(vec3(0, 1, 0), vec3(-1, 0, 0), vec3(0, 0, 1));
    driver.velocity = {0, 0, -1200};
    beginSpecial(combat, s.models[0], driver, 0, false);
    auto& wave = combat.specials.back();
    expect(wave.position == vec3(6, 21, 4) && wave.step == vec3(0, 0, -39),
           "Axel inherits the shifted body origin and front contact speed");
    driver.response = {};
    wave.radius = 200;
    mesh.clear();
    drawSpecials(mesh, s, match, camera);
    expect(mesh.at(0).position == vec3(6, 221, 4) && mesh[2].position == vec3(-34, 21, 4),
           "Axel holds the original bank angle and peak after the car levels");
    combat.specials.clear();

    // The beam runs along the texture's V axis and across decreasing U.
    s.effectSprites[7].push_back({{{{91, 71}, {91, 9}, {29, 71}, {29, 9}}}, 27});
    combat.beams.push_back({{0, 0, 0}, {0, 0, -1995}, {}, {-256, 0, 0}, {256, 0, 0}, 0, 1});
    mesh.clear();
    drawSpecials(mesh, s, match, camera);
    expect(mesh.at(0).uv == glm::vec2(91, 71) && mesh[1].uv == glm::vec2(91, 9) &&
               mesh[2].uv == glm::vec2(29, 71) && mesh[5].uv == glm::vec2(29, 9) &&
               mesh[6].uv == mesh[0].uv && mesh[11].uv == mesh[5].uv,
           "beam subdivisions each repeat all four rotated texture corners");
    expect(mesh.size() == 12 && mesh[0].position == vec3(-256, 0, -997) &&
               mesh[5].position == vec3(256, 0, -1995) && mesh[6].position == vec3(-256, 0, 0) &&
               mesh[11].position == vec3(256, 0, -997) && mesh[11].texture == 27,
           "map strip draws the far half first with a shared integer seam");
}
