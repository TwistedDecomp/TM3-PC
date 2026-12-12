#pragma once
#include "assets/disc.hpp"
#include <glm/glm.hpp>
#include <stdexcept>

namespace tm3 {
inline void require(bool ok, const char* reason) {
    if (!ok)
        throw std::runtime_error(reason);
}

// TM3Decomp's pointer-sized fields are 32-bit disc offsets. Decode explicitly
// and convert PSX +Y down, +Z forward into a right-handed, Y-up scene.
struct File {
    const Bytes& bytes;
    void check(size_t p, size_t n) const {
        require(p <= bytes.size() && n <= bytes.size() - p, "Truncated or invalid game data");
    }
    uint8_t u8(size_t p) const {
        check(p, 1);
        return bytes[p];
    }
    uint16_t u16(size_t p) const { return u8(p) | u8(p + 1) << 8; }
    int16_t i16(size_t p) const { return int16_t(u16(p)); }
    uint32_t u32(size_t p) const { return u16(p) | uint32_t(u16(p + 2)) << 16; }
    glm::vec3 point(size_t p) const { return glm::vec3(i16(p), -i16(p + 2), -i16(p + 4)); }
    glm::vec3 rgb(size_t p) const { return glm::vec3(u8(p), u8(p + 1), u8(p + 2)); }
    glm::vec2 uv(size_t p) const { return {u8(p), u8(p + 1)}; }
};

} // namespace tm3
