#include "game/battle/fixed.hpp"
#include "game/drive.hpp"
#include <algorithm>
#include <string_view>

namespace tm3 {
void Driver::impulseFeedback(vec3 impulse) {
    if (model)
        return;
    // buildWeaponImpulseThresholds on the Rev 1 impact and recoil tables
    // splits the first two of the six 616-unit bands at their midpoints.
    constexpr int thresholds[]{308, 770, 1848, 2464, 3080, 3696};
    auto rounded = (consoleVector(impulse * 4096.f) + 2048) >> 12;
    int magnitude = vectorLength(rounded);
    for (int i = 0; i < 6; ++i) {
        if (magnitude < thresholds[i]) {
            vibrate(1 + i);
            return;
        }
    }
    // applyContactImpulse retains preset 1 if no threshold matched.
    vibrate(1);
}

void Driver::specialFeedback(const CarModel& car) {
    // vehicleSpecialHandlers uses roster order, independent of the PC
    // selection list or the vehicle's position in the current match.
    constexpr std::array<std::string_view, 16> roster{
        "AUGER",  "AXEL",   "CLUBKID", "FIRE",  "FPOWER",  "GRIMM",   "HAMMER",   "MINION",
        "OUTLAW", "RDKILL", "SPECTRE", "SWEET", "THUMPER", "WARTHOG", "DARKSIDE", "PRIMEVAL"};
    auto it = std::find(roster.begin(), roster.end(), car.name);
    if (it != roster.end())
        vibrate(22 + (it - roster.begin()));
}
} // namespace tm3
