#pragma once
#include "game/drive.hpp"

namespace tm3 {
enum class View { InCar, Close, Medium, Far };

struct Camera {
    static constexpr float verticalFov = 58.f;
    View view = View::Far;
    vec3 eye{}, forward{0, 0, -1}, up{0, 1, 0};
    void cycle();
    void reset();
    void update(const Scene&, const Driver&, bool lookBack);

  private:
    bool initialized = false, reversed = false;
    vec3 lastPivot{};
};
} // namespace tm3
