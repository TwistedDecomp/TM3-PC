#pragma once
#include <glm/glm.hpp>

namespace tm3 {
// Work in the original coordinate system before signed shifts and rounding.
inline glm::ivec3 consoleVector(glm::vec3 v) {
    return glm::ivec3(glm::round(v * glm::vec3(1, -1, -1)));
}
inline glm::vec3 worldVector(glm::ivec3 v) {
    return glm::vec3(v.x, -v.y, -v.z);
}

// Return a Q12 direction using the original 16-bit GTE input registers.
glm::ivec3 normalizeQ12(glm::ivec3);
} // namespace tm3
