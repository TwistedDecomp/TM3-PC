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
void Match::step(const Scene& s, Controls input) {
    collected = respawned = false;
    if (outcome != Outcome::Playing)
        return;
    auto& player = drivers.front();
    pickups.advance();
    int active = opponents() + player.vitals.alive();
    for (size_t i = 0; i < drivers.size(); ++i) {
        auto& d = drivers[i];
        if (!d.vitals.alive()) {
            if (d.vitals.ready()) {
                int lives = d.vitals.reserves;
                auto slot = drivers.size() > 1 ? safestSpawn(s) : (d.spawn + 1);
                d.reset(s, slot, i);
                d.vitals.reserves = lives;
                respawned = true;
            }
            continue;
        }
        Controls controls = input;
        if (i) {
            if (player.vitals.alive())
                controls = ai[i].update(s, d, player);
            else
                controls = {};
        }
        d.step(s, controls);
        if (d.fallen)
            d.vitals.damage(d.vitals.health);
        if (pickups.collect(s, d, drivers.size(), active) && i == 0)
            collected = true;
    }
    target = -1;
    float best = 1e9f;
    for (size_t i = 0; i < drivers.size(); ++i) {
        for (size_t j = 0; j < i; j++) {
            auto& cooldown = contacts[i * drivers.size() + j];
            if (resolveImpact(s, drivers[i], drivers[j], cooldown > 0))
                cooldown = 12;
            else if (cooldown > 0)
                --cooldown;
        }
        if (i && drivers[i].vitals.alive()) {
            auto delta = drivers[i].position - player.position;
            float score = glm::length(delta) - 0.75f * glm::dot(delta, player.forward());
            if (score < best) {
                target = i;
                best = score;
            }
        }
    }
    if (player.vitals.eliminated())
        outcome = Outcome::Defeat;
    else if (drivers.size() > 1 && !opponents())
        outcome = Outcome::Victory;
}
} // namespace tm3
