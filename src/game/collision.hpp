#pragma once
#include "assets/scene.hpp"
namespace tm3 {
struct Hit {
    float fraction = 1;
    vec3 normal{};
    bool found = false;
    uint8_t surface = 0;
    int entry = -1;
    uint16_t material = 0;
};
enum class Trace { All, Road, Barrier };
Hit trace(const Scene&, vec3 from, vec3 to, Trace filter = Trace::All);
bool outsideMap(const Scene&, vec3 point);
// Combat traces compare Q12 fractions in tile and face order.
Hit traceMapSegment(const Scene&, vec3 from, vec3 to);
glm::ivec3 mapContact(glm::ivec3 start, glm::ivec3 end, const Hit& hit);
float groundHeight(const Scene&, vec3 from);
} // namespace tm3
