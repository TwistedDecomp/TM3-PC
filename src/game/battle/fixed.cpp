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

glm::ivec3 normalizeQ12(glm::ivec3 v) {
    // norm_register_core.c squares the three signed low halfwords, then
    // aligns the leading pair of bits to put the mantissa in [64, 255].
    uint32_t squared = 0;
    for (int i = 0; i < 3; ++i) {
        v[i] = int16_t(v[i]);
        squared += uint32_t(v[i] * v[i]);
    }
    if (!squared)
        return {};
    int exponent = (31 - std::countl_zero(squared)) / 2;
    int shift = 2 * exponent - 6;
    auto mantissa = shift < 0 ? squared << -shift : squared >> shift;
    // Evaluate the reciprocal root directly from the table's defining formula.
    int scale = int(32768.0 / std::sqrt(double(mantissa)));
    return (v * scale) >> exponent;
}
} // namespace tm3
