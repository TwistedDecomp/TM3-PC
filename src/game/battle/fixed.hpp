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

// normalizeVec32To16 uses the full sum of squares for map normals and springs.
int length32(glm::ivec3);
glm::ivec3 direction32(glm::ivec3, int length);
int squareRoot0(uint32_t squared);
int vectorLength(glm::ivec3);

// Return a Q12 direction using the original 16-bit GTE input registers.
glm::ivec3 normalizeQ12(glm::ivec3);

// Columns are in console coordinates. Keep the unshifted products for
// contact velocities, and shift once per component for positions.
struct RotationQ12 {
    glm::ivec3 right{4096, 0, 0}, down{0, 4096, 0}, forward{0, 0, 4096};
    glm::ivec3 rotateQ12(glm::ivec3 p) const { return right * p.x + down * p.y + forward * p.z; }
    glm::ivec3 rotate(glm::ivec3 p) const { return rotateQ12(p) >> 12; }
    glm::mat3 worldBasis() const {
        return glm::mat3(worldVector(right), -worldVector(down), -worldVector(forward)) / 4096.f;
    }
    void rotateX(int angle);
    void rotateY(int angle);
    void orthonormalize();
    void turnAbout(glm::ivec3 axis, int angle);
};
} // namespace tm3
