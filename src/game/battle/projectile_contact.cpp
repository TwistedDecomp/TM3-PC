#include "game/battle/projectile_contact.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/projectiles.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <optional>

namespace tm3 {
namespace {
using glm::ivec3;

// projectSegmentOntoFace on a local axis-aligned rectangle. Test its edges
// before dividing so a grazing hit survives Q12 truncation. For the reverse
// projection the interpolation starts at the other end of the segment.
std::optional<ivec3> project(ivec3 a, ivec3 b, ivec3 low, ivec3 high, int axis, bool upper) {
    if ((b[axis] > a[axis]) == upper)
        std::swap(a, b);
    int sign = upper ? 1 : -1;
    int span = (a[axis] - b[axis]) * sign;
    int depth = (a[axis] - (upper ? high[axis] : low[axis])) * sign;
    if (!span || depth < 0 || depth > span)
        return {};
    for (int i = 0; i < 3; ++i) {
        if (i == axis)
            continue;
        int64_t offset = int64_t(b[i] - a[i]) * depth;
        if (offset < int64_t(low[i] - a[i]) * span || offset > int64_t(high[i] - a[i]) * span)
            return {};
    }
    return a + (((b - a) * (depth * 4096 / span) + 2048) >> 12);
}

std::optional<ivec3> localContact(const ModelBounds& bounds, ivec3 a, ivec3 b) {
    auto first = consoleVector(bounds.low), second = consoleVector(bounds.high);
    auto low = glm::min(first, second), high = glm::max(first, second);
    auto inside = [&](ivec3 p) {
        return glm::all(glm::lessThan(low, p)) && glm::all(glm::lessThan(p, high));
    };
    // testContactAgainstVehicle tries each face in model order. Its endpoint
    // fallback runs on the first missed face, even if a later one crosses.
    if (auto front = project(a, b, low, high, 2, true))
        return front;
    if (inside(a))
        return a;
    if (inside(b))
        return b;
    if (auto back = project(a, b, low, high, 2, false))
        return back;
    for (int axis : {0, 1}) {
        if (auto lower = project(a, b, low, high, axis, false))
            return lower;
        if (auto upper = project(a, b, low, high, axis, true))
            return upper;
    }
    return {};
}

int32_t squared(ivec3 d) {
    uint32_t sum = 0;
    for (int i = 0; i < 3; ++i)
        sum += uint32_t(d[i]) * d[i];
    return int32_t(sum);
}
} // namespace

VehicleHit traceVehicles(const Scene& scene, std::span<const Driver> drivers, int owner, ivec3 start,
                         ivec3 end, int radius) {
    VehicleHit hit;
    auto center = worldVector((start + end) / 2);
    for (size_t i = 0; i < drivers.size(); ++i) {
        const auto& d = drivers[i];
        if (int(i) == owner || !d.vitals.alive() || !d.touches(scene, center, radius))
            continue;
        VehicleFrame frame(d);
        auto contact =
            localContact(scene.models[d.model].collisionBox(), frame.local(start), frame.local(end));
        // The original compares a local candidate to the saved world hit
        // before transforming the new point. Both subtract the world start.
        if (!contact || (hit.index >= 0 && squared(*contact - start) >= squared(hit.point - start)))
            continue;
        hit = {int(i), frame.world(*contact)};
    }
    return hit;
}

// advanceBulletFlight resolves the previous tick's record before moving.
// The intervening PC frame only interpolates the model for display.
void Combat::advanceProjectile(Scene& scene, Shot& shot, std::span<Driver> cars) {
    auto half = bulletStep(shot.velocity);
    if (++shot.age & 1) {
        if (!shot.pending())
            shot.position += half;
        return;
    }
    if (shot.pending()) {
        Driver* victim = nullptr;
        if (shot.pendingVehicle >= 0) {
            victim = &cars[shot.pendingVehicle];
            shot.position = shot.hitPosition;
        } else {
            damageObject(scene, shot.pendingTerrain.entry, shot.slot < 0 ? 20 : shot.damage,
                         shot.position);
        }
        impact(scene, shot, victim, shot.pendingTerrain);
        shot.age = shot.duration;
        return;
    }

    auto start = consoleVector(shot.position - half);
    auto end = start + consoleVector(half * 2.f);
    // Spectre disables terrain clipping at launch.
    if (shot.variant != 15) {
        auto terrain = trace(scene, worldVector(start), worldVector(end));
        if (terrain.found) {
            int fraction = int(4096 * terrain.fraction);
            end = start + (((end - start) * fraction + 2048) >> 12);
        } else if (std::abs(end.y) > 16384 || std::abs(end.x) > 32767 || std::abs(end.z) > 32767) {
            terrain.found = true;
            end = start;
        }
        shot.pendingTerrain = terrain;
    }
    shot.contactCenter = worldVector((start + end) / 2);
    shot.position = worldVector(end);
    steer(scene, shot, cars);
    if (shot.age >= shot.duration) {
        impact(scene, shot, nullptr, {});
        return;
    }
    // updatePatriotMissile updates both map and vehicle damage after flight.
    if (shot.variant == 14) {
        const auto& def = projectile(shot.variant);
        shot.damage = def.damage + roundQ12(def.damage * 4096 * (shot.age / 2) / def.lifetime);
    }
    int radius = vectorLength(end - start) / 2;
    auto contact = traceVehicles(scene, cars, shot.owner, start, end, radius);
    if (contact.index >= 0 &&
        (!shot.pendingTerrain.found || squared(contact.point - start) < squared(end - start))) {
        shot.pendingTerrain = {};
        shot.pendingVehicle = contact.index;
        cars[contact.index].vibrate(15);
        shot.hitPosition = worldVector(contact.point);
    }
}
} // namespace tm3
