#pragma once
#include "game/ai/pursuit.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/commands.hpp"
#include "game/battle/messages.hpp"
#include "game/pickups.hpp"

namespace tm3 {
enum class Outcome { Playing, Victory, Defeat };
class Match {
  public:
    std::vector<Driver> drivers;
    Pickups pickups;
    Combat combat;
    Messages messages;
    Outcome outcome = Outcome::Playing;
    bool collected = false, respawned = false, teleported = false;
    int target = -1;
    explicit Match(const Scene&);
    void restart(Scene&);
    void step(Scene&, Controls);
    int opponents() const;
    int pursuitTarget(size_t driver) const { return ai.at(driver).opponent; }
    size_t safestSpawn(const Scene&) const;

  private:
    bool turboHeld = false;
    CommandHistory commands;
    std::vector<Pursuit> ai;
    std::vector<int> contacts;
};
} // namespace tm3
