#include "game/battle/commands.hpp"
#include <algorithm>

namespace tm3 {
EnergyAction CommandHistory::read(unsigned directions, unsigned frame, bool frozen) {
    // vehicle_drive_settings.c and updateVehicleInput. Each entry is the set
    // of newly pressed buttons, including diagonals as a single input.
    static constexpr struct {
        EnergyAction action;
        std::array<unsigned, 4> pattern;
        int count;
    } commands[] = {
        {{Command::Jump, 400, "JUMP"}, {Up, Up, Left}, 3},
        {{Command::Freeze, 1600, "FREEZE"}, {Left, Right, Up}, 3},
        {{Command::Rear, 200, "REAR ATTACK"}, {Left, Right, Down}, 3},
        {{Command::Invisible, 1638, "INVISIBILITY"}, {Up, Down, Left, Right}, 4},
    };
    unsigned pressed = directions & ~held;
    held = directions;
    if (!pressed || frozen)
        return {};
    std::shift_left(history.begin(), history.end(), 1);
    history.back() = {pressed, frame / 2};
    for (auto& entry : commands) {
        auto first = history.end() - entry.count;
        if (history.back().tick - first->tick <= 23 &&
            std::equal(first, history.end(), entry.pattern.begin(),
                       [](Press p, unsigned key) { return p.buttons == key; })) {
            history = {};
            return entry.action;
        }
    }
    return {};
}
} // namespace tm3
