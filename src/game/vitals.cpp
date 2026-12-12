#include "game/vitals.hpp"
#include <algorithm>
namespace tm3 {
bool Vitals::damage(int amount) {
    if (!alive() || amount <= 0)
        return false;
    health = std::max(0, health - amount);
    if (alive())
        return false;
    if (reserves > 0) {
        --reserves;
        respawn = delay;
    }
    return true;
}
void Vitals::heal(int percent) {
    if (alive())
        health = std::min(maximum, health + maximum * percent / 100);
}
bool Vitals::ready() {
    if (!respawn || --respawn)
        return false;
    health = maximum;
    return true;
}
} // namespace tm3
