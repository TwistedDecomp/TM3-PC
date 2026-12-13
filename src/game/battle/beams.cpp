#include "game/battle/beams.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/contact.hpp"
#include "game/battle/fixed.hpp"
#include <algorithm>
#include <limits>

namespace tm3 {
namespace {
// buildTargetOrientation always seeds the right column from the horizontal
// heading, even when one component is zero.
RotationQ12 beamFrame(glm::ivec3 axis) {
    RotationQ12 frame;
    frame.forward = normalizeQ12(axis);
    frame.right = {frame.forward.z, 0, -frame.forward.x};
    frame.orthonormalize();
    return frame;
}

void aimDish(Combat& combat, const Scene& s, std::span<Driver> cars) {
    // updateGridEntity uses the first carrier, even when Radar is unselected.
    auto carrier = std::find_if(cars.begin(), cars.end(),
                                [](auto& d) { return d.vitals.alive() && d.inventory.ammo[Radar]; });
    if (carrier == cars.end())
        return;
    int best = std::numeric_limits<int>::max();
    for (auto& d : cars) {
        if (!d.vitals.alive() || &d == &*carrier)
            continue;
        auto delta = consoleVector(d.pivot(s)) - consoleVector(s.radarPivot);
        int distance = distance3D(vec3(delta));
        if (distance > 0 && distance < best) {
            best = distance;
            combat.radarDish = beamFrame(delta);
        }
    }
}
void impact(Combat& combat, Scene& s, const MapBeam& beam, vec3 point, const Hit& hit) {
    combat.damageObject(s, hit.entry, 800, beam.end);
    combat.startFire(point);
    combat.spawnParticle(s, point, 768, 0, {0, 700, 0});
    // map_strip_update.c passes no owner for the surface burst. Direct
    // beam contacts still use the firing vehicle.
    auto& ring = combat.specials.emplace_back(
        SpecialEffect{Effect::Blast, -1, point, 40, 0, 0, -1, 384, 3072, 3072});
    ring.texture = 5;
    ring.color = vec3(128);
    ring.height = 80;
    ring.radiusScale = 0x555;
}
} // namespace

void launchBeam(Combat& combat, const Scene& s, int owner, const vec3* marker) {
    auto target = std::find_if(s.targets.begin(), s.targets.end(), [](auto& p) { return p.kind == 2; });
    if (target == s.targets.end() || (!marker && s.radarDish.empty()))
        return;
    vec3 p = target->position;
    auto frame =
        beamFrame(marker ? consoleVector(*marker) - consoleVector(p) : combat.radarDish.forward);
    if (frame.forward == glm::ivec3{})
        return;
    // initializeMapStrip and updateMapStrip shift two separate products.
    auto velocity = scaleQ12(frame.forward, 30000);
    auto step = worldVector(scaleQ12(velocity, 0x88));
    auto left = worldVector(scaleQ12(frame.right, -256));
    auto right = worldVector(scaleQ12(frame.right, 256));
    unsigned id = combat.nextVoice++;
    combat.beams.push_back({p, p, step, left, right, owner, id});
    combat.beamTint = s.beamTint;
    combat.sounds.push_back({14, 0x49c, p, id, 0xa0});
    combat.sounds.push_back({14, 0x51c, p, 0, 256, SoundKind::Global});
}

void advanceBeams(Combat& combat, Scene& s, std::span<Driver> cars) {
    if (!s.radarDish.empty() && !(combat.tick & 1)) {
        aimDish(combat, s, cars);
        // updateGridEntity rebuilds the columns at the end of every update.
        combat.radarDish.orthonormalize();
    }
    std::erase_if(combat.beams, [&](MapBeam& beam) {
        if (++beam.age & 1)
            return false;
        combat.beamTint = glm::max(vec3(0), combat.beamTint - vec3(12));
        auto from = beam.end;
        // EffectPosition stores the advancing endpoint as three signed shorts.
        auto end = consoleVector(from + beam.step);
        beam.end = worldVector({int16_t(end.x), int16_t(end.y), int16_t(end.z)});
        auto midpoint = glm::trunc((from + beam.end) * .5f);
        auto hit = traceMapSegment(s, from, beam.end);
        bool stopped = hit.found && hit.entry < 0 && hit.surface == 7;
        if (!stopped) {
            if (hit.found) {
                auto point = mapContact(consoleVector(from), consoleVector(beam.end), hit);
                impact(combat, s, beam, worldVector(point), hit);
            }
            // Only the newly travelled section is a collision volume. The
            // full strip remains visible behind it until removal.
            int radius = vectorLength(consoleVector(beam.step)) / 2;
            for (auto& d : cars) {
                if (!d.vitals.alive() || !d.touches(s, midpoint, radius))
                    continue;
                if (!d.transmission.boosting)
                    combat.ignite(d);
                d.takeDamage(800, beam.owner);
            }
        }
        // Retail checks age++ > 45 at the end of each console update.
        bool expired = stopped || beam.age / 2 > 46;
        combat.sounds.push_back({14, expired ? 0 : 0x49c, midpoint, beam.voice, 0xa0});
        if (expired)
            combat.beamTint = {};
        return expired;
    });
}
} // namespace tm3
