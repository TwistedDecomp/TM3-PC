#pragma once
#include "assets/scene.hpp"
#include "game/battle/fixed.hpp"

namespace tm3 {
// setupVehicleContacts adjusts each bound before rotating the corners.
// Contacts 7 and 6 face forward. Remote and Eye use 4 and 5 at the rear.
inline std::array<glm::ivec3, 2> upperContacts(const CarModel& car, bool rear) {
    auto bounds = car.collisionBox();
    const auto& settings = car.vehicle;
    auto adjust = [](int extent, int adjustment) { return roundQ12(extent * (4096 + adjustment) / 2); };
    int y = roundQ12(-int(bounds.high.y) * settings.lowerBoundScale);
    int z = adjust(-int(rear ? bounds.high.z : bounds.low.z), settings.lengthAdjustment);
    return {{{adjust(int(bounds.low.x), settings.widthAdjustment), y, z},
             {adjust(int(bounds.high.x), settings.widthAdjustment), y, z}}};
}
} // namespace tm3
