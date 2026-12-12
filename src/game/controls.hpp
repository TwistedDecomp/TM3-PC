#pragma once
namespace tm3 {
struct Controls {
    int steer = 0, throttle = 0, reverse = 0;
    bool brake = false, lookBack = false, turbo = false, jump = false;
    bool primary = false, secondary = false;
    int target = -1;
    unsigned directions = 0;
};
} // namespace tm3
