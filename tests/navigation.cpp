#include "game/ai/pursuit.hpp"
#include "test.hpp"

using namespace tm3;
void testNavigation() {
    Scene scene;
    auto& nav = scene.navigation;
    nav.nodes = {{{0, 100}, 0, 0, 80, true, {{1, 1000}}}, {{1000, 0}, 0, 0, 80, true, {}}};
    nav.regions.push_back({-100, 500, {{{500, 100}, {500, -100}, true}}});
    auto& floor = nav.regions.front();
    Driver car;
    Driver target;
    target.model = 1;
    target.position.x = 1000;
    Pursuit ai;
    expect(!visibleContact(scene, car, target), "navigation edge blocks firing lane");
    expect(navigationBlocked(floor, {0, 0}, {500, 100}) &&
               !navigationBlocked(floor, {0, 0}, {500, 101}) &&
               !navigationBlocked(floor, {1000, 0}, {0, 0}) &&
               !navigationBlocked(floor, {500, 0}, {500, 200}),
           "one-sided navigation segment includes endpoints and excludes parallel travel");
    ai.beginRoute(scene, car, {0, 1});
    expect(ai.route == std::vector<int>{0, 1}, "blocked route keeps the first waypoint");
    floor.slots[0].enabled = false;
    expect(visibleContact(scene, car, target), "disabled edge clears firing lane");
    ai.beginRoute(scene, car, {0, 1});
    expect(ai.route == std::vector<int>{1}, "clear route begins at the second waypoint");
    floor.slots[0] = {{9000, 100}, {9000, -100}, true};
    nav.nodes[1].position.x = 11000;
    ai.beginRoute(scene, car, {0, 1});
    expect(ai.route == std::vector<int>{1}, "route probe ends at twice the Q12 direction");
    ai.beginRoute(scene, car, {0});
    expect(ai.route == std::vector<int>{0}, "single waypoint stays intact");
}
