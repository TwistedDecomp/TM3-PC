#include "game/battle/match.hpp"
#include "test.hpp"
using namespace tm3;

namespace {
void testRetaliation() {
    Scene s;
    s.models.resize(3);
    s.navigation.nodes = {{{0, -1600}, 0, 0, 128, true, {{1, 1}}}, {{0, 0}, 0, 0, 128, true, {}}};
    std::array<Driver, 3> cars;
    std::array<Pursuit, 3> ai;
    auto& car = cars[1];
    auto& driver = ai[1];
    car.model = 1;
    car.position.z = -1600;
    cars[2].model = 2;
    auto react = [&] { driver.reactToDamage(s, car, cars, ai); };
    driver.setOpponent(2);
    car.takeDamage(100, 2);
    car.takeDamage(100, -1);
    react();
    expect(!driver.playerDamage, "computer and unowned damage cannot provoke retaliation");
    car.takeDamage(800, 0);
    car.takeDamage(1000, 0);
    react();
    expect(driver.playerDamage == 1800 && driver.opponent == 2, "threshold is strict");
    ai[2].setOpponent(0);
    car.takeDamage(10, 0);
    react();
    expect(driver.playerDamage == 1810 && driver.opponent == 2,
           "full roster retains accumulated damage");
    ai[2].setOpponent(-1);
    react();
    expect(driver.opponent == 2, "a slot opening alone does not trigger pursuit");
    car.takeDamage(10, 0);
    react();
    expect(driver.opponent == 0 && !driver.playerDamage && driver.route == std::vector<int>{0, 1},
           "next hit redirects pursuit along a valid path");
    car.takeDamage(10, 0);
    react();
    expect(!driver.playerDamage, "current player pursuit does not accumulate damage");

    driver.setOpponent(-1);
    driver.timedRoam = true;
    driver.route = {0};
    s.models[1].vehicle.damageTargetThreshold = 1000;
    s.navigation.nodes[0].edges.clear();
    car.vitals.health = car.vitals.maximum;
    car.takeDamage(1001, 0);
    react();
    expect(!driver.playerDamage && driver.opponent < 0 && driver.timedRoam,
           "unsuccessful retaliation spends the total without changing owner");
    s.navigation.nodes[0].edges = {{1, 1}};
    car.takeDamage(1000, 0);
    car.takeDamage(-30, 0);
    react();
    expect(driver.playerDamage == 970, "signed ring falloff adjusts damage total");
    car.takeDamage(31, 0);
    react();
    expect(driver.opponent == 0 && !driver.timedRoam, "damage interrupts a timed detour");
    driver.setOpponent(2);
    car.takeDamage(50, 0);
    react();
    expect(driver.playerDamage == 50, "new pursuit accumulates from zero");
    driver.setOpponent(-1);
    expect(!driver.playerDamage, "owner switch clears damage totals");
    car.takeDamage(car.vitals.health, 0);
    expect(car.playerHits.empty(), "fatal hits do not request pursuit");
}

void testCombatSectors() {
    Scene s;
    s.models.resize(2);
    std::array<Driver, 2> cars;
    auto& actor = cars[1];
    actor.model = 1;
    auto& target = cars[0];
    auto& spec = s.models[1].vehicle;
    auto trigger = [&] {
        Pursuit cpu;
        Controls controls;
        cpu.chooseAction(s, actor, cars, Combat{}, controls);
        return controls.primary;
    };
    target.position = {0, 0, -800};
    expect(trigger(), "level car faces target");
    actor.up = glm::normalize(vec3(0, 1, .4f));
    expect(!trigger(), "tilted forward column moves target out of the narrow sector");
    actor.up = {0, 1, 0};
    target.position = {};
    expect(!trigger(), "zero displacement gives a quarter turn");
    target.position.z = -4000;
    expect(trigger(), "SquareRoot0 rounds a 4000-unit gap into the middle band");
    target.position.z = -4096;
    expect(!trigger(), "far band suppresses machine guns");
    target.navigationPosition = vec3(0, 0, -800);
    expect(trigger(), "targeting uses the previous map sample");
    spec.targetRadius = 800;
    expect(!trigger(), "strict search radius at sampled position");
    target.navigationPosition.reset();
    actor.position.z = .49f;
    target.position.z = -799.51f;
    expect(!trigger(), "round both map positions before subtracting");
}

void testRampApproach() {
    Scene s;
    s.models.resize(2);
    s.navigation.nodes = {{{0, 0}, 3, 0, 600, true, {{1, 1}}},
                          {{0, -4480}, 4, 0, 1200, true, {{2, 1}}},
                          {{0, -12448}, 0, 0, 600, true, {}}};
    std::array<Driver, 2> cars;
    auto& car = cars[1];
    car.model = 1;
    car.speed = 3400;
    Pursuit cpu;
    cpu.route = {0, 1, 2};
    auto u = cpu.update(s, car, cars);
    expect(cpu.turbo == 240 && u.throttle && !u.brake, "aligned turbo node starts a ramp run");
    car.position.z = -3600;
    u = cpu.update(s, car, cars);
    expect(cpu.route.front() == 2 && u.throttle && !u.brake,
           "passing the direction marker keeps turbo through takeoff");
    cpu.opponent = 0;
    cars[0].position.z = -11000;
    u = cpu.update(s, car, cars);
    expect(cpu.route.empty() && u.throttle && !u.brake, "acquiring a distant target preserves turbo");
    cars[0].position.z = -4400;
    u = cpu.update(s, car, cars);
    expect(u.brake, "a close target still permits braking");
}

void testPursuit() {
    Scene s;
    s.models.resize(3);
    std::array<Driver, 3> cars;
    std::array<Pursuit, 3> ai;
    auto& player = cars[0];
    auto& first = cars[1];
    auto& second = cars[2];
    first.model = 1;
    second.model = 2;
    first.position = {0, 0, -2000};
    second.position = {0, 0, -4000};
    s.navigation.nodes = {{{0, -2000}, 0, 0, 128, true, {{1, 1}}},
                          {{0, -4000}, 0, 0, 128, true, {{2, 1}}},
                          {{0, -6000}, 0, 0, 128, true, {}}};
    auto& a = ai[1];
    auto& b = ai[2];
    expect(a.roam(s.navigation, 0, 2) == std::vector<int>{0, 1}, "roam to requested depth");
    expect(a.roam(s.navigation, 0, 15) == std::vector<int>{0, 1, 2}, "roam to last reachable node");
    a.plan(s, first, cars, ai);
    b.plan(s, second, cars, ai);
    expect(a.opponent == 0 && b.opponent == 1, "second pursuer acquires visible computer driver");
    a.pathDelay = 0;
    player.invisible = 50;
    a.plan(s, first, cars, ai);
    expect(a.opponent == 0 && a.pathDelay == 0, "no detour timer during lost contact");
    player.invisible = 0;
    a.plan(s, first, cars, ai);
    expect(a.opponent < 0 && a.timedRoam && a.route.size() >= 2, "detour releases player");
    a.plan(s, first, cars, ai);
    expect(a.opponent < 0, "timed detour must finish before normal acquisition");

    Combat combat;
    Controls input;
    first.vitals.health = 0;
    combat.tick = 1;
    b.drive(s, second, cars, ai, combat, input);
    expect(b.opponent == -1 && input.target == -1, "lost pursuit clears before decision phase");
    combat.tick = 5;
    b.drive(s, second, cars, ai, combat, input);
    expect(b.opponent == 0 && input.target == 0, "surviving driver takes over pursuit");

    // An eligible front contact can trigger a shot aimed at a different
    // vehicle. An uncached selection cannot acquire a computer driver.
    first.vitals.health = 4096;
    player.position = {2000, 0, -4000};
    first.position = {0, 0, -5500};
    auto& settings = s.models[2].vehicle;
    settings.weights[1] = 100;
    settings.actions[1][Homing] = 100;
    b.actionDelay = 0;
    input = {};
    b.chooseAction(s, second, cars, combat, input);
    expect(input.secondary && input.target == 0 && b.actionDelay == settings.actionInterval,
           "weapon sector does not replace pursuit lock");
    input.primary = false;
    combat.fire(s, cars, 2, input);
    expect(combat.shots.back().target == 0, "CPU launches on pursuit target");
    second.inventory.cooldown() = 0;
    input.target = -1;
    combat.fire(s, cars, 2, input);
    expect(combat.shots.size() == 2 && combat.shots.back().target == -1,
           "CPU fallback lock rejects another computer driver");
    second.inventory.cooldown() = 0;
    input.lookBack = true;
    input.target = 1;
    combat.fire(s, cars, 2, input);
    expect(combat.shots.size() == 3 && combat.shots.back().target == 1 &&
               combat.shots.back().velocity.z > 0,
           "rear attack keeps cached CPU lock");
}
} // namespace

void testActions() {
    testRetaliation();
    testRampApproach();
    testCombatSectors();
    testPursuit();
    Scene s;
    s.models.resize(2);
    std::array<Driver, 2> cars;
    auto& actor = cars[1];
    actor.model = 1;
    auto& target = cars[0];
    target.position = {0, 0, -800};
    auto& spec = s.models[1].vehicle;
    spec.weights[1] = 100;
    spec.actions[1][Fire] = 100;
    spec.actionInterval = 2;
    Combat c;
    Pursuit cpu;
    cpu.opponent = 0;
    Controls input;
    auto frame = [&]() {
        c.beginFrame();
        input = {};
        return cpu.combatInput(s, actor, cars, c, input);
    };
    for (int i = 0; i < 2; ++i) {
        frame();
        expect(!input.primary && !input.secondary, "wait for driver's combat phase");
    }
    frame();
    expect(input.primary && input.secondary && input.target == 0 && actor.inventory.selected == Fire,
           "first action on phase one");
    for (int i = 1; i <= 24; ++i) {
        frame();
        expect(input.primary && input.secondary == (i == 24), "guns held between action decisions");
    }
    target.invisible = 360;
    for (int i = 0; i < 8; ++i)
        frame();
    expect(!input.primary && !input.secondary, "lose target on next phase");
    target.invisible = 0;
    cpu.jumpDelay = 0;
    cpu.invisibleDelay = 0;
    auto choose = [&]() {
        input = {};
        return cpu.chooseAction(s, actor, cars, c, input);
    };
    target.position = {800, 0, 0};
    expect(choose() == Command::None && cpu.jumpDelay == 0 && cpu.invisibleDelay == 0,
           "no narrow target");
    target.position = {0, 0, 800};
    expect(choose() == Command::Jump && cpu.jumpDelay >= 0 && cpu.jumpDelay < 225 &&
               !cpu.invisibleDelay && !input.secondary,
           "rear target, jump takes priority");
    cpu.jumpDelay = 1;
    expect(choose() == Command::Invisible && cpu.invisibleDelay >= 225 && cpu.invisibleDelay < 900 &&
               !input.secondary,
           "normal difficulty invisibility");
    cpu.jumpDelay = 50;
    target.position.z = -800;
    cpu.actionDelay = 0;
    c.tick = 2;
    actor.inventory.cooldowns[Fire] = 2;
    for (int i = 0; i < 4; ++i) {
        frame();
        expect(input.secondary == (i < 3), "CPU request persists until cooldown clears");
        c.fire(s, cars, 1, input);
    }
    expect(actor.inventory.cooldown() == 59, "one delayed CPU shot");
    c = {};
    actor.inventory = {};
    cpu.actionDelay = 0;
    spec.actions[1].fill(0);
    spec.actions[1][Remote] = 100;
    spec.proximity[0] = {400, 100};
    choose();
    expect(input.secondary && cpu.remoteDelay == 75 && actor.inventory.selected == Remote,
           "Remote deployment countdown");
    c.fire(s, cars, 1, input);
    actor.position.x = 500;
    target.position = {2000, 0, 500};
    for (int i = 0; i < 75; ++i) {
        choose();
        expect(!input.secondary, "Remote waits when no other car is nearby");
    }
    actor.position.x = 400;
    choose();
    expect(!input.secondary && !cpu.remoteDelay, "Remote timeout still requires clearance");
    actor.position.x = 401;
    choose();
    expect(input.secondary && cpu.remoteDelay == -1, "safe timeout detonation");
    target.vitals.health = 0;
    cpu.actionDelay = 0;
    choose();
    expect(cpu.actionDelay == spec.alternateActionInterval, "alternate interval while player is absent");

    // Keep one grounded opponent lined up for enough AI phases to exercise
    // both commands in Match, independent of the navigation controller.
    s.collision.push_back(
        {{0, 1, 0}, {{{-4000, 0, 4000}, {4000, 0, 4000}, {4000, 0, -4000}, {-4000, 0, -4000}}}, 4});
    s.spawns = {{{0, 0, -800}, {0, 0, -1}}, {{0, 0, 0}, {0, 0, -1}}};
    spec.weights.fill(0);
    for (auto& car : s.models)
        car.extent = {50, 100, 100};
    s.models[0].vehicle.playerHealth = 100000;
    Match m(s);
    auto& opponent = m.drivers.back();
    // Move the player between phases. Its target sample stays at the
    // previous location until the next phase-zero decision.
    auto& player = m.drivers.front();
    auto start = glm::round(player.bodyOrigin());
    m.step(s, {});
    player.position.x += 80;
    for (int i = 1; i < 8; ++i)
        m.step(s, {});
    expect(player.navigationPosition == start, "player sample held for eight steps");
    auto moved = glm::round(player.bodyOrigin());
    m.step(s, {});
    expect(moved != start && player.navigationPosition == moved, "player sample refreshed");
    bool jumped = false;
    for (int i = 0; i < 8000 && !opponent.invisible; ++i) {
        opponent.position = {};
        opponent.yaw = 0;
        opponent.velocity = {};
        opponent.speed = 0;
        opponent.suspension.grounded = 4;
        m.step(s, {});
        jumped |= opponent.velocity.y > 1000 && opponent.specialEnergy == Driver::energyLimit;
    }
    expect(jumped && opponent.invisible == 360, "CPU jump and invisibility reach match simulation");
    for (int i = 0; i < 360; i++)
        m.step(s, {});
    expect(!opponent.invisible && m.outcome == Outcome::Playing,
           "CPU visibility returns after six seconds");
}
