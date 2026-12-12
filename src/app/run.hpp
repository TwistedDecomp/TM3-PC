#pragma once
#include "assets/disc.hpp"
namespace tm3 {
struct RunOptions {
    bool preview = false;
    bool smoke = false, music = true, effects = true;
};
void run(Disc& disc, size_t world, size_t car, RunOptions options);
} // namespace tm3
