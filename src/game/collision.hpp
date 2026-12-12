#pragma once
#include "assets/scene.hpp"
namespace tm3 {
struct Hit {
    float fraction = 1;
    vec3 normal{};
    bool found = false;
};
Hit trace(const Scene&, vec3 from, vec3 to);
} // namespace tm3
