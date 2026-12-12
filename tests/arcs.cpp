#include "game/battle/combat.hpp"
#include "test.hpp"
using namespace tm3;
void testArcs() {
    Scene s;
    s.models.resize(3);
    s.models[0].name = "OUTLAW";
    for (auto& m : s.models)
        m.extent = {60, 120, 110};
    std::array<Driver, 3> cars;
    Combat c;
    auto& player = cars[0];
    auto& target = cars[1];
    auto& second = cars[2];
    auto fire = [&](int slot) {
        c = {};
        cars = {};
        target.model = 1;
        second.model = 2;
        target.position = {0, 0, -800};
        second.position = {0, 0, 900};
        player.inventory.selected = slot;
        player.inventory.ammo[slot] = 1;
        Controls input;
        input.secondary = true;
        c.fire(s, cars, 0, input);
        expect(!player.inventory.ammo[slot], "arc consumes ammo");
    };
    auto advance = [&](int frames) {
        while (frames--) {
            c.beginFrame();
            c.update(s, cars);
        }
    };
    fire(Special);
    expect(c.arcs.size() == 1 && c.sounds.at(0).pitch == 0x616, "Outlaw sound and node");
    advance(2);
    auto& links = c.arcs.at(0).links;
    expect(links.size() == 2 && links[0].target == 1 && links[1].target == 2 && links[0].count >= 3 &&
               links[0].points[0] == vec3(0, 60, 0) && links[0].end == vec3(0, 60, -800),
           "simultaneous ribbons start and end at pivots");
    float launch = target.velocity.y;
    advance(2);
    expect(launch > 0 && target.velocity.y == launch && target.vitals.health == 4076 &&
               second.vitals.health == 4076 && player.vitals.health == 4096,
           "Outlaw launch once, damage each tick");
    target.position = {2048, 0, 0};
    second.position = {1300, 0, 1600};
    advance(2);
    expect(links.size() == 1 && links.front().target < 0 && links.front().count >= 3,
           "octagonal range and rotating idle ribbon");
    target.position = {0, 0, -800};
    advance(2);
    expect(target.velocity.y == 2 * launch && links.front().target == 1, "reacquisition lifts again");
    advance(172);
    expect(!c.arcs.empty(), "Outlaw 90 ticks");
    advance(2);
    expect(c.arcs.empty(), "Outlaw expiry");
    fire(Special);
    auto voice = c.sounds.at(0).voice;
    player.vitals.health = 0;
    advance(1);
    expect(c.arcs.empty() && voice && c.sounds.at(0).voice == voice && !c.sounds.front().pitch,
           "Outlaw node and loop removed with owner");
    s.targets = {{{0, 300, 0}, 3, 0}, {{0, 350, 0}, 5, 0}, {{0, 1300, 0}, 2, 0}, {{0, 12000, 0}, 5, 0}};
    for (auto slot : {Ship, Lightning}) {
        fire(slot);
        bool ship = slot == Ship;
        auto& node = c.arcs.at(0);
        expect(c.arcs.size() == (ship ? 2 : 1) && node.owner == -1 && node.range == (ship ? 6144 : 8192),
               "map target kind and range");
        target.position.y = 400;
        second.position = {0, 0, 7200};
        advance(2);
        expect(node.links.front().target == 0 && node.links.size() == (ship ? 1 : 2) &&
                   target.vitals.health == 4096,
               "acquire only cars below the map node");
        expect(player.vitals.health == 4096 - (ship ? 20 : 10) &&
                   std::abs(player.velocity.y - launch * (ship ? 1.f / 3 : 1.f)) < .01f,
               "map effects include activator");
        player.position.y = 500;
        advance(2);
        expect(node.links.front().target == 0, "height gate only at first contact");
        advance(180);
        expect(c.arcs.empty() && !c.arcFlash, "map effect clears");
    }
}
