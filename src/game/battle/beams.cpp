#include "game/battle/beams.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/contact.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
#include <limits>

namespace tm3 {
namespace {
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
        auto delta = d.pivot(s) - s.radarPivot;
        int distance = distance3D(delta);
        if (distance > 0 && distance < best) {
            best = distance;
            combat.radarDirection = glm::normalize(delta);
        }
    }
}
void impact(Combat& combat, Scene& s, const MapBeam& beam, vec3 point, const Hit& hit) {
    combat.damageObject(s, hit.entry, 800, beam.end);
    combat.fires.push_back({point, 0, 480, 128});
    combat.sounds.push_back({10, 1400, point});
    combat.spawnParticle(s, point, 768, 0, {0, 700, 0});
    combat.sounds.push_back({0, 1000, point});
    auto& ring = combat.specials.emplace_back(
        SpecialEffect{Effect::Blast, beam.owner, point, 40, 0, 0, -1, 384, 3072, 3072});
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
    auto axis = marker ? *marker - p : combat.radarDirection;
    if (glm::length(axis) < .001f)
        return;
    axis = glm::normalize(axis);
    auto side = glm::cross(axis, vec3(0, 1, 0));
    side = glm::length(side) < .001f ? vec3(1, 0, 0) : glm::normalize(side);
    auto velocity = glm::round(glm::round(axis * 4096.f) * (30000.f / 4096));
    unsigned id = combat.nextVoice++;
    combat.beams.push_back({p, p, flightStep(velocity) * 2.f, side * 256.f, owner, id});
    combat.beamTint = s.beamTint;
    combat.sounds.push_back({14, 0x49c, p, id});
    combat.sounds.push_back({14, 4096, p});
}

void advanceBeams(Combat& combat, Scene& s, std::span<Driver> cars) {
    if (!s.radarDish.empty() && !(combat.tick & 1))
        aimDish(combat, s, cars);
    std::erase_if(combat.beams, [&](MapBeam& beam) {
        if (++beam.age & 1)
            return false;
        combat.beamTint = glm::max(vec3(0), combat.beamTint - vec3(12));
        auto from = beam.end;
        beam.end += beam.step;
        auto midpoint = glm::trunc((from + beam.end) * .5f);
        auto hit = trace(s, from, beam.end);
        bool stopped = hit.found && hit.entry < 0 && hit.surface == 7;
        if (!stopped) {
            if (hit.found)
                impact(combat, s, beam, glm::round(glm::mix(from, beam.end, hit.fraction)), hit);
            // Only the newly travelled section is a collision volume. The
            // full strip remains visible behind it until removal.
            int radius = vectorLength(consoleVector(beam.step)) / 2;
            for (auto& d : cars) {
                if (!d.vitals.alive() || !d.touches(s, midpoint, radius))
                    continue;
                combat.ignite(d);
                d.takeDamage(800, beam.owner);
            }
        }
        // Retail checks age++ > 45 at the end of each console update.
        bool expired = stopped || beam.age / 2 > 46;
        combat.sounds.push_back({14, expired ? 0 : 0x49c, midpoint, beam.voice});
        if (expired)
            combat.beamTint = {};
        return expired;
    });
}
} // namespace tm3
