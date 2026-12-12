#include "assets/pickups.hpp"
#include "assets/mesh.hpp"

namespace tm3 {
void loadPickups(Scene& s, File f, size_t p, size_t end, size_t count) {
    constexpr unsigned turbo = 14;
    size_t settings = f.u32(8);
    int scale = settings == f.u32(12) ? 4096 : f.i16(settings + 0x10e);
    require(scale >= 0, "Invalid pickup respawn scale");
    // PickupSpawn follows the 12-byte MapSpawn header. Linked pickups
    // stay hidden until the corresponding destructible has been released.
    for (size_t i = 0; i < count; i++) {
        require(p + 12 <= end, "Missing map spawn");
        auto size = f.u16(p + 10);
        require(size >= 12 && p + size <= end, "Invalid map spawn");
        if (f.u8(p) == 2) {
            require(size >= 20, "Truncated pickup");
            if (f.u8(p + 12) == turbo && f.u32(p + 16) == 0xffffffffu) {
                int factor = f.u8(p + 13);
                int seconds = (scale * factor + 2048) >> 12;
                s.turboSpawns.push_back({f.point(p + 4), factor == 255 ? -1 : seconds * 30});
            }
        }
        p += size;
    }
    if (s.turboSpawns.empty())
        return;
    const size_t geometry = f.u32(20), model = geometry + turbo * 8;
    const size_t polygons = geometry + 156, points = polygons + 20ull * f.u32(geometry + 136);
    const size_t first = f.u16(model + 2), vertices = f.u8(model), faces = f.u8(model + 1);
    size_t face = polygons + f.u32(model + 4);
    require(faces && face + 20 * faces <= points && first + vertices <= f.u32(geometry + 140) &&
                points + 8 * (first + vertices) <= f.u32(24),
            "Invalid pickup model");
    for (size_t j = 0; j < faces; j++, face += 20) {
        auto code = f.u8(face + 3);
        require(code == 0x30 || code == 0x38, "Invalid pickup polygon");
        Polygon v{};
        for (int k = 0; k < (code == 0x38 ? 4 : 3); k++) {
            size_t local = f.u8(face + 4 + k);
            require(local < vertices, "Invalid pickup vertex");
            v[k] = {f.point(points + 8 * (first + local)),
                    {},
                    f.rgb(k ? face + 4 + 4 * k : face) / 255.f,
                    ~0u};
        }
        emit(s.turboModel, v, code == 0x38);
    }
}
} // namespace tm3
