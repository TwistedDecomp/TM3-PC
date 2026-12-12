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
} // namespace tm3
