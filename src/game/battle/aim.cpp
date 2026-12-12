#include "game/battle/combat.hpp"
#include "game/battle/contact.hpp"
#include "game/battle/fixed.hpp"
#include <algorithm>
#include <limits>

namespace tm3 {
int selectTarget(const Scene& s, std::span<const Driver> drivers, size_t owner, bool rear) {
    const auto& shooter = drivers[owner];
    const glm::ivec3 origin(consoleVector(shooter.bodyOrigin()));
    const glm::ivec3 center(consoleVector(shooter.pivot(s)));
    const glm::ivec3 axis(consoleVector(shooter.aimAxis(rear) * 4096.f));
    constexpr int minimum = std::numeric_limits<int>::min();
    int best = minimum, selected = -1;
    for (size_t i = 0; i < drivers.size(); ++i) {
        if (i == owner || !drivers[i].vitals.alive())
            continue;
        // vehicle_aim_target.c measures range between entity centers. Aim
        // starts at the transform origin and only X/Z enter the final dot.
        glm::ivec3 point(consoleVector(drivers[i].pivot(s)));
        int range = std::max(1, distance3D(vec3(point - center)));
        auto direction = normalizeQ12(point - origin);
        int alignment = axis.x * direction.x + axis.z * direction.z;
        int weight = (alignment * 16 + 2048) >> 12;
        int score = alignment >= 0 ? weight - range : minimum + std::abs(weight + range);
        if (score >= best) {
            best = score;
            selected = int(i);
        }
    }
    return selected;
}
} // namespace tm3
