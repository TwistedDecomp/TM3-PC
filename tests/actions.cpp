#include "game/battle/match.hpp"
#include "test.hpp"
using namespace tm3;

void testActions() {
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
