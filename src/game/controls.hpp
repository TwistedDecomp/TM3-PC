#pragma once
namespace tm3 {
struct Controls {
    int steer = 0, throttle = 0, reverse = 0;
    bool brake = false, lookBack = false, turbo = false, jump = false;
};
} // namespace tm3
