#pragma once
#include "assets/reader.hpp"
#include "assets/scene.hpp"

namespace tm3 {
inline void upload(auto& scene, File f, size_t p) {
    size_t x = f.u16(p), y = f.u16(p + 2), w = f.u16(p + 4), h = f.u16(p + 6);
    require(w && h && x + w <= 1024 && y + h <= 512, "Invalid VRAM rectangle");
    f.check(p + 8, w * h * 2);
    for (size_t row = 0; row < h; ++row)
        for (size_t i = 0; i < w; ++i)
            scene.vram[(y + row) * 1024 + x + i] = f.u16(p + 8 + 2 * (row * w + i));
}

using Polygon = std::array<Vertex, 4>;
inline void emit(Mesh& mesh, const Polygon& v, bool quad) {
    mesh.insert(mesh.end(), {v[0], v[1], v[2]});
    if (quad)
        mesh.insert(mesh.end(), {v[1], v[3], v[2]});
}

inline QuadTexture quadTexture(File f, size_t tex) {
    return {{f.uv(tex), f.uv(tex + 4), f.uv(tex + 8), f.uv(tex + 10)},
            f.u16(tex + 6) | uint32_t(f.u16(tex + 2)) << 16};
}

inline Vertex textured(File f, vec3 position, size_t rgb, size_t tex, int i) {
    static constexpr int deltas[]{0, 4, 8, 10};
    uint32_t key = f.u16(tex + 6) | uint32_t(f.u16(tex + 2)) << 16;
    return {position, f.uv(tex + deltas[i]), f.rgb(rgb) / 128.f, key};
}

} // namespace tm3
