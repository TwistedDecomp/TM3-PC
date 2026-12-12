#pragma once
#include "game/drive.hpp"

namespace tm3 {
struct PickupState : PickupSpawn {
    int remaining = 0;
    float angle = 0;
};
class Pickups {
  public:
    explicit Pickups(const Scene& scene);
    void advance();
    void release(int entry);
    bool collect(const Scene&, Driver&, int roster = 1, int active = 1);
    bool step(const Scene& scene, Driver& driver) {
        advance();
        return collect(scene, driver);
    }
    const auto& items() const { return states; }

  private:
    std::vector<PickupState> states;
};
} // namespace tm3
