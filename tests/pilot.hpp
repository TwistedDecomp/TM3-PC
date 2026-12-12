#pragma once
#include "game/battle/match.hpp"
#include <algorithm>
#include <cmath>
namespace tm3 {
struct Pilot {
    int backing = 0, slow = 0, elapsed = 0;
    bool gotPickup = false;
    Controls decide(const Match& match) {
        auto& p = match.drivers.front();
        Controls u;
        if (match.target < 0 || !p.vitals.alive())
            return u;
        auto delta = match.drivers[match.target].position - p.position;
        gotPickup |= match.collected;
        // Head for the Rain pickup across the road before pursuing opponents.
        bool collecting = !gotPickup && elapsed++ < 720;
        if (collecting)
            delta = match.pickups.items().at(31).position - p.position;
        float gap = glm::length(delta);
        float align = glm::dot(p.forward(), delta) / std::max(1.f, gap);
        float side = glm::dot(glm::cross(p.forward(), vec3(0, 1, 0)), delta);
        u.primary = !collecting;
        u.lookBack = align < -.7f;
        u.secondary = !collecting && std::abs(align) > .85f && gap < 4000 &&
                      (!u.lookBack || p.inventory.selected != Napalm);
        if (match.combat.active(0, p.inventory.selected)) {
            u.secondary = false;
            for (const auto& shot : match.combat.shots)
                // Drive clear before triggering a planted bomb.
                if (!shot.owner && shot.detonable() && shot.age >= 12 &&
                    (shot.slot != Remote || glm::distance(shot.position, p.position) > 2048))
                    u.secondary = true;
        } else if (p.inventory.cooldown() > 0 || p.triggerHeld)
            u.secondary = false;
        u.steer = std::abs(side) > 35 ? (side > 0 ? 16 : -16) : 0;
        if (backing > 0) {
            u.reverse = 15;
            u.steer = -u.steer;
            --backing;
        } else {
            if (std::abs(p.speed) < 100)
                slow++;
            else
                slow = 0;
            if (slow > 60) {
                backing = 60;
                slow = 0;
            }
            // Ease off in a tight turn to avoid orbiting a slower opponent.
            u.brake = align < .5f && p.speed > 800;
            u.throttle = u.brake ? 0 : 15;
            u.turbo = !collecting && gap > 2000 && align > .9f;
        }
        return u;
    }
};
} // namespace tm3
