#pragma once
#include "game/drive.hpp"

namespace tm3 {
struct Shot;
enum class Mount { Left, Right, Center };
float vehicleIntercept(const Scene&, const Driver&, vec3 start, vec3 motion);
vec3 mountPosition(const CarModel&, const Driver&, Mount);
void contactImpulse(const CarModel&, Driver&, vec3 impulse);
vec3 flightStep(vec3 velocity);
vec3 bulletStep(vec3 velocity);
} // namespace tm3
