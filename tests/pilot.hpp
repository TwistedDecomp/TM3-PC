#pragma once
#include "game/battle/match.hpp"
#include <algorithm>
#include <cmath>
namespace tm3 {
struct Pilot {
    int backing = 0, slow = 0, elapsed = 0;
    bool gotPickup = false;
    vec3 checkpoint{};
    int confined = 0, detour = 0;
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
        // A car pushing into a wall can have wheel speed and make no
        // progress. Back out, then cross the obstruction at an angle.
        if (gap < 2000 || glm::distance(p.position, checkpoint) > 600) {
            checkpoint = p.position;
            confined = 0;
        } else if (++confined >= 600) {
            confined = slow = 0;
            backing = 75;
            detour = 90;
        }
        if (backing > 0) {
            u.reverse = 15;
            u.steer = detour ? -16 : -u.steer;
            --backing;
        } else if (detour > 0) {
            --detour;
            u.throttle = 15;
            u.steer = detour > 60 ? 16 : 0;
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
            // Reserve one second of turbo for getting out of a fire.
            u.turbo = !collecting && gap > 2000 && align > .9f && p.transmission.energy > 600;
        }
        // Drive out of ground fires and extinguish the car when turbo is available.
        if (p.burnTicks && u.throttle)
            u.turbo = true;
        return u;
    }
};
} // namespace tm3
