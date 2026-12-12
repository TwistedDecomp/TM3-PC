#pragma once
#include <cstdint>
#include <glm/glm.hpp>

namespace tm3 {
// Work in the original coordinate system before signed shifts and rounding.
inline glm::ivec3 consoleVector(glm::vec3 v) { return glm::ivec3(glm::round(v * glm::vec3(1, -1, -1))); }
inline glm::vec3 worldVector(glm::ivec3 v) { return glm::vec3(v.x, -v.y, -v.z); }

inline int roundQ12(int v) { return (v + 2048) >> 12; }
inline int dotQ12(glm::ivec3 a, glm::ivec3 b) { return roundQ12(a.x * b.x + a.y * b.y + a.z * b.z); }
// GPF and GPL shift the product directly, including negative components.
inline glm::ivec3 scaleQ12(glm::ivec3 v, int scale) { return (v * scale) >> 12; }
glm::ivec2 cosSinQ12(int angle);

int squareRoot0(uint32_t squared);
int vectorLength(glm::ivec3);

// Return a Q12 direction using the original 16-bit GTE input registers.
glm::ivec3 normalizeQ12(glm::ivec3);
} // namespace tm3
