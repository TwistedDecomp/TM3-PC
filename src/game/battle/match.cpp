#include "game/battle/match.hpp"
#include "game/battle/impact.hpp"
#include <algorithm>
namespace tm3 {
Match::Match(const Scene& s)
    : pickups(s), ai(s.models.size()), contacts(s.models.size() * s.models.size()) {
    for (size_t i = 0; i < s.models.size(); ++i) {
        auto slot = i ? safestSpawn(s) : 0;
        drivers.emplace_back().reset(s, slot, i);
    }
}
void Match::restart(Scene& scene) {
    for (auto& obj : scene.objects)
        obj.reset();
    size_t next = drivers.front().spawn + 1;
    *this = Match(scene);
    if (drivers.size() == 1)
        drivers.front().reset(scene, next);
}
int Match::opponents() const {
    return std::count_if(drivers.begin() + 1, drivers.end(), [](auto& d) { return d.vitals.alive(); });
}
size_t Match::safestSpawn(const Scene& s) const {
    size_t best = 0;
    float greatest = -1;
    for (size_t i = 0; i < s.spawns.size(); ++i) {
        float nearest = 1e9f;
        for (auto& d : drivers)
            if (d.vitals.alive())
                nearest = std::min(nearest, glm::distance(s.spawns[i].position, d.position));
        if (nearest > greatest) {
            best = i;
            greatest = nearest;
        }
    }
    return best;
}
void Match::step(Scene& s, Controls input) {
    collected = respawned = teleported = false;
    drivers.front().rumbleRequests.clear();
    messages.step();
    combat.beginFrame();
    combat.advanceDebris(s);
    if (outcome != Outcome::Playing)
        return;
    // Save the live set before consuming last tick's collision grid. A
    // fatal stream contact still gets one wreck and a full respawn delay.
    unsigned living = 0;
    for (size_t i = 0; i < drivers.size(); ++i)
        if (drivers[i].vitals.alive())
            living |= 1u << i;
    combat.beforeVehicles(s, drivers);
    auto& player = drivers.front();
    pickups.advance();
    int active = opponents() + player.vitals.alive();
    for (size_t i = 0; i < drivers.size(); ++i) {
        auto& d = drivers[i];
        if (!d.vitals.alive()) {
            if (!i)
                commands = {};
            if (!(living & (1u << i)) && d.vitals.ready()) {
                int lives = d.vitals.reserves;
                auto slot = drivers.size() > 1 ? safestSpawn(s) : (d.spawn + 1);
                d.reset(s, slot, i);
                d.vitals.reserves = lives;
                respawned = true;
            }
            continue;
        }
        // Each driver's map position is sampled on its own control phase,
        // including the player. Other drivers see that sample until it changes.
        if (!d.navigationPosition || ai[i].decisionFrame(d, combat))
            d.navigationPosition = glm::round(d.bodyOrigin());
        Controls controls = input;
        Command action = Command::None;
        if (i)
            action = ai[i].drive(s, d, drivers, ai, combat, controls);
        if (d.invisible)
            --d.invisible;
        if (!i) {
            auto entry = commands.read(controls.directions, combat.tick - 1, d.frozen > 0);
            if (entry.cost > d.specialEnergy)
                messages.push("LOW SPECIAL ENERGY");
            else if (entry.command != Command::None) {
                d.specialEnergy -= entry.cost;
                action = entry.command;
                messages.push(entry.label);
            }
        }
        if (d.frozen > 0) {
            --d.frozen;
            controls = {};
            controls.brake = true;
        }
        auto energy = d.transmission.energy;
        if (!i) {
            if (!energy && controls.turbo && !turboHeld)
                messages.push("NO TURBO ENERGY");
            turboHeld = controls.turbo;
            if (controls.secondary && !d.triggerHeld && !d.inventory.ammo[d.inventory.selected])
                messages.push("EMPTY INVENTORY");
            if (action == Command::Jump && d.suspension.grounded < 3)
                messages.push("TOO FEW GROUNDED WHEELS");
            if (action != Command::Jump && controls.jump && !d.jumpHeld) {
                if (d.specialEnergy < 400)
                    messages.push("LOW SPECIAL ENERGY");
                else if (d.suspension.grounded < 3)
                    messages.push("TOO FEW GROUNDED WHEELS");
            }
        }
        d.step(s, controls, action == Command::Jump);
        if (!i && energy && !d.transmission.energy)
            messages.push("TURBO DEPLETED");
        for (auto& portal : s.portals) {
            if (!d.touches(s, portal.origin, portal.radius))
                continue;
            d.position = portal.destination;
            d.frameOrigin.reset();
            d.lastStepOrigin.reset();
            d.navigationPosition.reset();
            d.yaw = std::atan2(portal.forward.x, -portal.forward.z);
            d.velocity = {};
            d.frontMotion = {};
            d.response = {};
            d.up = {0, 1, 0};
            d.drillPose.reset();
            d.speed = d.steering = 0;
            d.suspension = {};
            d.fallen = false;
            ai[i].route.clear();
            ai[i].search = ai[i].reverse = ai[i].stalled = 0;
            ai[i].lastTrigger = -1;
            if (!i)
                teleported = true;
            combat.sounds.push_back({11, 0x640, d.position});
            break;
        }
        combat.fire(s, drivers, i, controls);
        if (d.vitals.alive()) {
            if (action == Command::Invisible)
                d.invisible = 360;
            if (action == Command::Freeze)
                combat.freeze(s, drivers, i);
            if (action == Command::Rear) {
                auto slot = d.inventory.selected;
                if (slot == Dummy)
                    messages.push("WEAPON DOESN'T FIRE");
                else if (!d.inventory.ammo[slot])
                    messages.push("NONE IN INVENTORY");
                else
                    combat.fireSelected(s, drivers, i, true, selectTarget(s, drivers, i, true));
            }
        }
        if (!i && d.vitals.alive() && !(combat.tick & 1)) {
            auto& car = s.models[d.model];
            d.inventory.regenerate(car.regenSeconds, car.specialLimit);
        }
        if (d.fallen)
            d.vitals.damage(d.vitals.health);
        if (pickups.collect(s, d, drivers.size(), active)) {
            if (i == 0)
                collected = true;
            combat.sounds.push_back({5, 2000, d.pivot(s)});
        }
    }
    combat.update(s, drivers);
    for (auto entry : combat.destroyed)
        pickups.release(entry);
    for (size_t i = 0; i < drivers.size(); ++i) {
        for (size_t j = 0; j < i; j++) {
            auto& cooldown = contacts[i * drivers.size() + j];
            // vehicle_frame.c drops a pair after a full missed tick.
            if (resolveImpact(s, drivers[i], drivers[j], cooldown > 0, combat.specials, &combat.sounds))
                cooldown = 2;
            else if (cooldown > 0)
                --cooldown;
        }
    }
    for (size_t i = 0; i < drivers.size(); i++)
        if ((living & (1u << i)) && !drivers[i].vitals.alive()) {
            ai[i].setOpponent(-1);
            combat.explode(s, drivers[i]);
            drivers[i].vibrate(17);
            if (!i)
                messages.push(player.vitals.eliminated() ? "NO LIVES LEFT"
                              : player.vitals.reserves   ? "2 LIVES LEFT"
                                                         : "ONE LIFE LEFT");
        }
    for (size_t i = 1; i < drivers.size(); ++i)
        if (!drivers[i].playerHits.empty())
            ai[i].reactToDamage(s, drivers[i], drivers, ai);
    target = selectTarget(s, drivers, 0, input.lookBack);
    if (player.vitals.eliminated())
        outcome = Outcome::Defeat;
    else if (drivers.size() > 1 && !opponents())
        outcome = Outcome::Victory;
}
} // namespace tm3
