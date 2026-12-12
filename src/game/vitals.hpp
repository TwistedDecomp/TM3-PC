#pragma once

namespace tm3 {
struct Vitals {
    int maximum = 4096, health = maximum;
    int reserves = 2, respawn = 0;
    static constexpr int delay = 150 * 2;
    bool alive() const { return health > 0; }
    bool eliminated() const { return !alive() && !respawn; }
    bool damaged() const { return 2 * health < maximum; }
    // Returns true exactly on the transition to destroyed.
    bool damage(int amount);
    void heal(int percent);
    bool ready();
};
} // namespace tm3
