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
    Scene arena;
    arena.models.resize(3);
    std::array<Driver, 3> drivers;
    auto& actor = drivers[1];
    actor.model = 1;
    drivers[2].model = 2;
    drivers[2].position = {0, 0, -700};
    drivers[0].position = {700, 0, 0};
    auto& spec = arena.models[1].vehicle;
    spec.weights[1] = 40;
    spec.actions[1][6] = 100;
    Controls action;
    Pursuit cpu;
    cpu.opponent = 2;
    Combat combat;
    cpu.chooseAction(arena, actor, drivers, combat, action);
    expect(action.target == 2 && action.primary && action.secondary &&
               actor.inventory.selected == Napalm,
           "second napalm choice targets nearby opponent");
    drivers[2].vitals.health = 100;
    action = {};
    cpu.chooseAction(arena, actor, drivers, combat, action);
    expect(!action.primary && !action.secondary, "skip low health CPU");
    spec.proximity[0] = {500, 150};
    cpu.remoteDelay = 75;
    cpu.remotePosition = {600, 0, 0};
    combat.shots.push_back({{600, 0, 0}, {}, {}, 1, -1, Remote, 0, 36000, 800, 0, 0, -2});
    cpu.chooseAction(arena, actor, drivers, combat, action);
    expect(action.secondary && actor.inventory.selected == Remote, "proximity before action timer");
    for (int slot : {Rain, Special}) {
        auto& shot = combat.shots.front();
        shot.slot = slot;
        shot.variant = slot == Rain ? 7 : 16;
        shot.age = 3;
        shot.position = {802, 0, 0};
        shot.velocity = {6144, 0, 0};
        spec.proximity[slot == Rain ? 1 : 2] = {500, 25};
        action = {};
        cpu.chooseAction(arena, actor, drivers, combat, action);
        expect(action.secondary && actor.inventory.selected == slot,
               "CPU checks the completed endpoint before triggering a moving shot");
    }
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
    // Overlapping vehicles on a 45-degree bank. At this displacement the
    // original flat separation would put every wheel below the probe limit.
    Scene bank;
    bank.models.front().extent = {120, 110, 130};
    bank.models.front().vehicle.halfTrack = 100;
    bank.models.front().vehicle.halfLength = 130;
    bank.collision.push_back(
        {glm::normalize(vec3(-1, 1, 0)),
         {{{-500, -500, 500}, {500, 500, 500}, {500, 500, -500}, {-500, -500, -500}}},
         4});
    Driver low, high;
    high.position = {5, 5, 0};
    expect(resolveImpact(bank, low, high, false) && high.position.x > 64 &&
               high.position.x - high.position.y <= 40.01f,
           "ram stays on bank");
    bank.collision.push_back(
        {{-1, 0, 0}, {{{80, 80, -500}, {80, 80, 500}, {80, 500, 500}, {80, 500, -500}}}, 4});
    low = high = Driver{};
    high.position = {5, 5, 0};
    expect(resolveImpact(bank, low, high, false) && high.position.x < 80, "ram stops before crest wall");
    // The normal of an angled barrier can point through its neighbor.
    // A ram toward the corner must leave the car inside both faces.
    Scene corner;
    corner.models = bank.models;
    corner.models.front().vehicle.halfTrack = 65;
    corner.models.front().vehicle.halfLength = 150;
    corner.collision.push_back({glm::normalize(vec3(4, 0, -1)),
                                {{{0, 60, 0}, {0, 500, 0}, {100, 500, 400}, {100, 60, 400}}},
                                4});
    corner.collision.push_back({{0, 0, 1}, {{{0, 60, 0}, {400, 60, 0}, {400, 500, 0}, {0, 500, 0}}}, 4});
    low = high = Driver{};
    low.position = {5, 0, 1};
    high.position = {15, 0, 1};
    expect(resolveImpact(corner, low, high, false) && low.position.z > 0 &&
               low.position.x > low.position.z * .25f,
           "ram clearance respects adjacent wall");
    low.position = {.4f, 30, 1};
    low.yaw = 2.1f;
    low.velocity = {-20, 0, -79};
    low.step(corner, {});
    expect(low.position.z > 0 && low.position.x > low.position.z * .25f,
           "chassis center cannot pass through a corner straddled by both bumpers");
    {
        Scene tunnel;
        tunnel.models.front().extent = {60, 110, 100};
        tunnel.collision.push_back(
            {glm::normalize(vec3(0, -1, -1)),
             {{{100, -20, 200}, {-100, -20, 200}, {-100, 150, 30}, {100, 150, 30}}},
             4});
        Driver bumper, pinned;
        bumper.position = {0, -10, -40};
        pinned.position = {0, -10, 75};
        expect(resolveImpact(tunnel, bumper, pinned, false) && pinned.position.z < 80,
               "ram keeps a tall car under an overhanging bank");
        tunnel.collision.front() = {
            glm::normalize(vec3(0, -1, -2)),
            {{{100, -140, 200}, {-100, -140, 200}, {-100, 200, 30}, {100, 200, 30}}},
            4};
        tunnel.collision.push_back(
            {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
        for (int tick = 0; tick < 120; ++tick) {
            pinned.velocity.z = 800;
            pinned.step(tunnel, {});
            expect(pinned.position.y >= -12.01f && pinned.suspension.grounded &&
                       pinned.position.y + 110 + 2 * pinned.position.z <= 260.01f,
                   "sustained pressure cannot wedge a car through the road");
        }
    }
    // Slowly sliding along an oblique wall at large world coordinates
    // rounds X and Z differently. Exercise a full second of that drift.
    Scene slope;
    slope.collision.push_back(
        {glm::normalize(vec3(64, 0, -1)),
         {{{-11016, -5000, -1024}, {-11016, 5000, -1024}, {-10984, 5000, 1024}, {-10984, -5000, 1024}}},
         4});
    Driver sliding;
    sliding.position = {-10999.99f, 0, 0};
    sliding.velocity = {-0.045f, 0, -2.88f};
    for (int frame = 0; frame < 60; ++frame) {
        sliding.step(slope, {});
        expect(sliding.position.x + 11000.f >= sliding.position.z / 64.f,
               "grazing motion stays on the inside of an angled barrier");
    }
    {
        Match probe(s);
        auto& cpu = probe.drivers[1].inventory;
        expect(cpu.ammo[Fire] == -1 && cpu.ammo[Special] == -1, "unlimited CPU rounds");
        Controls attack;
        attack.secondary = true;
        for (auto slot : {Fire, Speed, Fire}) {
            cpu.selected = slot;
            probe.combat.fire(s, probe.drivers, 1, attack);
        }
        expect(probe.combat.shots.size() == 2 && cpu.ammo[Speed] == -1 && cpu.cooldown() == 59 &&
                   cpu.cooldowns[Speed] == 12,
               "direct CPU selection retains separate slot timers");
        attack.lookBack = true;
        probe.combat.fire(s, probe.drivers, 1, attack);
        expect(probe.combat.shots.size() == 3 && cpu.cooldown() == 60 &&
                   probe.combat.shots.back().frame.forward.z < 0,
               "CPU rear action bypasses cooldown");
    }
    {
        Match recharge(s);
        auto& bag = recharge.drivers.front().inventory;
        bag.regenTicks = s.models.front().regenSeconds * 30 - 1;
        for (int step = 0; step < 3; ++step) {
            recharge.step(s, {});
            expect(bag.ammo[Special] == 2, "recharge waits for a full console tick");
        }
        recharge.step(s, {});
        expect(bag.ammo[Special] == 3 && bag.regenTicks == 0, "recharge during live match");
        recharge.restart(s);
        expect(recharge.drivers.front().inventory.ammo[Special] == 2, "reset special rounds");
    }
    Match m(s);
    auto& a = m.drivers[0];
    auto& b = m.drivers[1];
    auto& c = m.drivers[2];
    expect(b.spawn == 3 && c.spawn == 2 && m.opponents() == 2, "farthest free spawn");
    b.position = {0, 0, -150};
    a.velocity = {0, 0, -1500};
    a.frameOrigin = a.position + vec3(0, 0, 50);
    expect(resolveImpact(s, a, b, false) && a.vitals.health == 4044 && b.vitals.health == 4044,
           "ram damage");
    b.position = {0, 0, -150};
    a.velocity = {0, 0, -1500};
    a.frameOrigin = a.position + vec3(0, 0, 50);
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
