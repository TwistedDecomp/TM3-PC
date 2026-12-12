#include "game/battle/match.hpp"
#include "test.hpp"
using namespace tm3;

void testCommands() {
    CommandHistory history;
    history.read(Up, 0, false);
    history.read(Up, 1, false);
    expect(history.read(Left, 2, false).command == Command::None, "holding up is one press");
    history.read(Left, 3, false);
    history.read(Right, 10, false);
    expect(history.read(Up, 48, false).command == Command::Freeze, "23 ticks inclusive");
    history.read(Left, 50, false);
    history.read(Right, 52, false);
    expect(history.read(Down, 98, false).command == Command::None, "command timeout");
    history.read(Left | Up, 100, false);
    history.read(Right, 102, false);
    expect(history.read(Down, 104, false).command == Command::None, "ignore diagonal");
    history.read(Left, 106, false);
    history.read(Right, 108, false);
    expect(history.read(Up, 110, true).command == Command::None &&
               history.read(Up, 112, false).command == Command::None,
           "no buffered press during freeze");

    Scene s;
    s.collision.push_back(
        {{0, 1, 0}, {{{-5000, 0, 5000}, {5000, 0, 5000}, {5000, 0, -5000}, {-5000, 0, -5000}}}, 4});
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    s.models[0].mounts[2] = {0, 60, -120};
    s.models[0].extent = {60, 120, 110};
    Match m(s);
    auto sequence = [&](std::initializer_list<Direction> keys) {
        for (auto key : keys) {
            m.step(s, {});
            Controls c;
            c.directions = key;
            m.step(s, c);
        }
    };
    auto player = [&]() -> Driver& { return m.drivers.front(); };
    sequence({Up, Up, Left});
    expect(player().velocity.y > 1000 && player().specialEnergy == 3697, "paid jump");
    sequence({Up, Up, Left});
    expect(player().specialEnergy == 3303 && player().velocity.y < 1227,
           "airborne jump still costs energy");
    m.restart(s);
    player().inventory.cooldown() = 30;
    sequence({Left, Right, Up});
    auto& inv = player().inventory;
    expect(m.combat.shots.size() == 1 && m.combat.shots.front().slot == Freeze && !inv.ammo[Freeze] &&
               inv.selected == Special && inv.cooldown() == 24 && player().specialEnergy == 2497,
           "Freeze independent of selected weapon");
    inv.selected = Fire;
    sequence({Left, Right, Down});
    expect(m.combat.shots.size() == 2 && m.combat.shots.back().velocity.z > 0 && inv.ammo[Fire] == 1 &&
               inv.cooldown() == 60 && player().specialEnergy == 2303,
           "rear attack overrides cooldown and spends ammo");
    inv.ammo[Fire] = 0;
    sequence({Left, Right, Down});
    expect(inv.ammo[Fire] == 0 && m.messages.lines().back() == "NONE IN INVENTORY", "empty rear attack");
    m.restart(s);
    player().specialEnergy = 100;
    sequence({Left, Right, Up});
    expect(m.combat.shots.empty() && player().specialEnergy == 106 &&
               m.messages.lines().back() == "LOW SPECIAL ENERGY",
           "insufficient energy");
    m.restart(s);
    sequence({Up, Down, Left, Right});
    expect(player().invisible == 360 && player().specialEnergy == 2459, "invisibility cost");
    for (int i = 0; i < 359; ++i)
        m.step(s, {});
    expect(player().invisible == 1, "invisibility before timeout");
    m.step(s, {});
    expect(!player().invisible, "invisibility ends at six seconds");

    s.models.resize(2);
    std::array<Driver, 2> cars;
    cars[0].position.z = -800;
    cars[1].model = 1;
    Pursuit ai;
    Controls out;
    ai.chooseAction(s, cars[1], cars, m.combat, out);
    expect(out.primary, "AI guns track visible car");
    cars[0].invisible = 10;
    ai.chooseAction(s, cars[1], cars, m.combat, out);
    expect(!out.primary, "AI firing list excludes invisible cars");
}
