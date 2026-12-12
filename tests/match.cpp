#include "game/battle/match.hpp"
#include "game/battle/impact.hpp"
#include "test.hpp"
using namespace tm3;

void testMatch() {
    Messages messages;
    for (auto line : {"A", "B", "C", "D"})
        messages.push(line);
    expect(messages.lines().size() == 3 && messages.lines().front() == "B", "HUD row limit");
    for (int i = 0; i < 119; ++i)
        messages.step();
    expect(messages.lines().front() == "B", "HUD remains for two seconds");
    messages.step();
    expect(messages.lines().front() == "C", "HUD advances one row");
    Navigation nav;
    nav.nodes.resize(4);
    for (auto& node : nav.nodes)
        node.enabled = true;
    nav.nodes[0].edges = {{1, 10}, {2, 1}};
    nav.nodes[2].edges = {{1, 3}, {3, 15}};
    nav.nodes[1].edges = {{3, 2}};
    expect(findRoute(nav, 0, 3) == std::vector<int>{0, 2, 1, 3}, "lowest cost directed path");
    nav.nodes[1].enabled = false;
    expect(findRoute(nav, 0, 3) == std::vector<int>{0, 2, 3}, "skip disabled nodes");
    expect(findRoute(nav, 3, 0).empty(), "one-way navigation");

    Scene s;
    s.models.resize(3);
    for (auto& model : s.models)
        model.extent = {60, 110, 130};
    s.collision.push_back(
        {{0, 1, 0}, {{{-5000, 0, 5000}, {5000, 0, 5000}, {5000, 0, -5000}, {-5000, 0, -5000}}}, 4});
    for (float x : {0.f, 500.f, -3500.f, 3600.f})
        s.spawns.push_back({{x, 0, 0}, {0, 0, -1}});
    Match m(s);
    auto& a = m.drivers[0];
    auto& b = m.drivers[1];
    auto& c = m.drivers[2];
    expect(b.spawn == 3 && c.spawn == 2 && m.opponents() == 2, "farthest free spawn");
    b.position = {0, 0, -150};
    a.velocity = {0, 0, -1500};
    expect(resolveImpact(s, a, b, false) && a.vitals.health == 4044 && b.vitals.health == 4044,
           "ram damage");
    b.position = {0, 0, -150};
    a.velocity = {0, 0, -1500};
    expect(resolveImpact(s, a, b, true) && a.vitals.health == 4044, "sustained contact");
    b.vitals.damage(5000);
    c.vitals.damage(5000);
    m.step(s, {});
    expect(m.outcome == Outcome::Victory, "last opponent destroyed");
    Match restart(s);
    expect(restart.opponents() == 2 && restart.outcome == Outcome::Playing, "restart restores roster");
    restart.drivers.front().vitals.reserves = 0;
    restart.drivers.front().vitals.damage(5000);
    restart.step(s, {});
    expect(restart.outcome == Outcome::Defeat, "no reserve cars");
}
