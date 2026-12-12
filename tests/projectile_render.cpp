#include "render/effects.hpp"
#include "test.hpp"

using namespace tm3;
void testProjectileRender() {
    Scene s;
    s.models.front().extent = {60, 120, 100};
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    Match match(s);
    Mesh mesh;
    Camera camera;
    auto& shot = match.combat.shots.emplace_back();
    shot.position = {0, 200, 0};
    shot.heading = {0, 0, -1};
    shot.slot = Rain;
    shot.variant = 7;
    auto ranges = buildEffects(mesh, s, match, camera);
    auto corner = [&](int i) { return mesh.at(ranges.opaqueEnd + i).position; };
    expect(ranges.shadowEnd == ranges.opaqueEnd + 6 && corner(0) == vec3(-50, 2, 90) &&
               corner(1) == vec3(50, 2, 90) && corner(2) == vec3(-4, 2, -90) &&
               corner(5) == vec3(4, 2, -90),
           "Rain shadow tapers toward the nose");
    shot.slot = Special;
    shot.variant = 16;
    ranges = buildEffects(mesh, s, match, camera);
    expect(ranges.shadowEnd == ranges.opaqueEnd + 6 && corner(0) == vec3(-64, 2, 64) &&
               corner(5) == vec3(64, 2, -64),
           "Sweet Tooth head casts a square shadow independently of the car model");
    shot.position.x = 450;
    ranges = buildEffects(mesh, s, match, camera);
    expect(ranges.shadowEnd == ranges.opaqueEnd, "skip incomplete shadow at a ledge");
    shot.position.x = 0;
    shot.slot = Power;
    shot.variant = 2;
    ranges = buildEffects(mesh, s, match, camera);
    expect(ranges.shadowEnd == ranges.opaqueEnd, "Power has no projected shadow");
}
