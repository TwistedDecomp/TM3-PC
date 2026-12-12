#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace tm3 {
enum Direction : unsigned { Up = 1, Down = 2, Left = 4, Right = 8 };
enum class Command { None, Jump, Freeze, Rear, Invisible };
struct EnergyAction {
    Command command = Command::None;
    int cost = 0;
    std::string_view label;
};

class CommandHistory {
    struct Press {
        unsigned buttons = 0, tick = 0;
    };
    std::array<Press, 5> history{};
    unsigned held = 0;

  public:
    EnergyAction read(unsigned directions, unsigned frame, bool frozen);
};
} // namespace tm3
