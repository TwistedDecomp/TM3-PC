#include "game/battle/fixed.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace tm3 {
glm::ivec2 cosSinQ12(int angle) {
    double radians = angle * (2 * std::numbers::pi / 4096);
    return {int(std::round(std::cos(radians) * 4096)), int(std::round(std::sin(radians) * 4096))};
}

namespace {
uint32_t squaredLength(glm::ivec3 v) {
    uint32_t result = 0;
    for (int i = 0; i < 3; ++i) {
        int component = int16_t(v[i]);
        result += uint32_t(component * component);
    }
    return result;
}

// The two routines align the leading bit pair for the same 192 mantissas.
struct RootParts {
    int exponent;
    uint32_t mantissa;
    explicit RootParts(uint32_t squared) {
        exponent = (31 - std::countl_zero(squared)) / 2;
        int shift = 2 * exponent - 6;
        mantissa = shift < 0 ? squared << -shift : squared >> shift;
    }
};
} // namespace

int length32(glm::ivec3 v) {
    uint64_t sum = 0;
    for (int i = 0; i < 3; ++i)
        sum += uint64_t(int64_t(v[i]) * v[i]);
    return int(std::sqrt(double(sum)));
}

glm::ivec3 direction32(glm::ivec3 v, int length) {
    int scale = length ? 0x40000000 / length : 0;
    for (int i = 0; i < 3; ++i)
        v[i] = int((int64_t(v[i]) * scale + 0x20000) >> 18);
    return v;
}

int squareRoot0(uint32_t squared) {
    if (!squared)
        return 0;
    RootParts parts(squared);
    int scale = int(512.0 * std::sqrt(double(parts.mantissa)));
    return (scale << parts.exponent) >> 12;
}

int vectorLength(glm::ivec3 v) { return squareRoot0(squaredLength(v)); }

glm::ivec3 normalizeQ12(glm::ivec3 v) {
    auto squared = squaredLength(v);
    if (!squared)
        return {};
    RootParts parts(squared);
    int scale = int(32768.0 / std::sqrt(double(parts.mantissa)));
    for (int i = 0; i < 3; ++i)
        v[i] = (int16_t(v[i]) * scale) >> parts.exponent;
    return v;
}

// RotMatrixX/Y rotate pairs of rows in console axes. Each matrix
// operation truncates its own products before the following rotation.
void RotationQ12::rotateX(int angle) {
    auto cs = cosSinQ12(angle);
    for (auto* column : {&right, &down, &forward}) {
        int y = column->y, z = column->z;
        column->y = (y * cs.x - z * cs.y) >> 12;
        column->z = (z * cs.x + y * cs.y) >> 12;
    }
}

void RotationQ12::rotateY(int angle) {
    auto cs = cosSinQ12(angle);
    for (auto* column : {&right, &down, &forward}) {
        int x = column->x, z = column->z;
        column->x = (x * cs.x + z * cs.y) >> 12;
        column->z = (z * cs.x - x * cs.y) >> 12;
    }
}

void RotationQ12::orthonormalize() {
    auto cross = [](glm::ivec3 a, glm::ivec3 b) {
        return glm::ivec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x) >> 12;
    };
    forward = normalizeQ12(forward);
    auto normal = cross(forward, right);
    if (normal == glm::ivec3{})
        normal = cross(forward, forward.x ? glm::ivec3(0, 0, -4096) : glm::ivec3(4096, 0, 0));
    down = normalizeQ12(normal);
    right = cross(down, forward);
}

void RotationQ12::turnAbout(glm::ivec3 axis, int angle) {
    // quaternionFromAxisAngle truncates the half angle. quaternionToMatrix
    // rounds each double product before the additions and subtractions.
    auto cs = cosSinQ12(angle / 2);
    auto q = (axis * cs.y + 2048) >> 12;
    auto product = [](int a, int b) { return roundQ12(2 * a * b); };
    int xx = product(q.x, q.x), yy = product(q.y, q.y), zz = product(q.z, q.z);
    int xy = product(q.x, q.y), xz = product(q.x, q.z), yz = product(q.y, q.z);
    int wx = product(cs.x, q.x), wy = product(cs.x, q.y), wz = product(cs.x, q.z);
    RotationQ12 turn{{4096 - yy - zz, xy + wz, xz - wy},
                     {xy - wz, 4096 - xx - zz, yz + wx},
                     {xz + wy, yz - wx, 4096 - xx - yy}};
    forward = turn.rotate(forward);
    right = turn.rotate(right);
    orthonormalize();
}
} // namespace tm3
