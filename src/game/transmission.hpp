#pragma once
#include "assets/vehicle.hpp"
#include "game/controls.hpp"

namespace tm3 {
struct Transmission {
    static constexpr int capacity = 4096;
    int energy = capacity;
    int gear = 2; // reverse, disconnected, first through fourth
    int shiftInput = 0;
    bool boosting = false;
    float gearSpeed = 0;
    float step(const DriveSettings&, Controls, float speed, bool computer = false);
};
} // namespace tm3
