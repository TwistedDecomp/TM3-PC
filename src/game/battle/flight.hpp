#pragma once
#include "game/drive.hpp"

namespace tm3 {
struct Shot;
enum class Mount { Left, Right, Center };
int projectedSpeed(const Driver&, glm::ivec3 axis, Mount contact = Mount::Center);
vec3 mountPosition(const CarModel&, const Driver&, Mount);
void applyPendingImpulse(const CarModel&, Driver&);
void contactImpulseQ12(const CarModel&, Driver&, glm::ivec3 force);
void contactImpulse(const CarModel&, Driver&, vec3 impulse);
vec3 flightStep(vec3 velocity);
vec3 bulletStep(vec3 velocity);
} // namespace tm3
