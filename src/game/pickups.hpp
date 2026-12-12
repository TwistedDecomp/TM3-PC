#pragma once
#include "game/drive.hpp"

namespace tm3 {
struct PickupState {
    vec3 position;
    int respawnTicks;
    int remaining = 0;
    float angle = 0;
};
class Pickups {
  public:
    explicit Pickups(const Scene& scene);
    bool step(const Scene&, Driver&);
    const auto& items() const { return states; }

  private:
    std::vector<PickupState> states;
};
} // namespace tm3
