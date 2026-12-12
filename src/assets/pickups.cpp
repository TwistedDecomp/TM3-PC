#include "assets/pickups.hpp"
#include "assets/mesh.hpp"
#include <algorithm>

namespace tm3 {
void loadPickups(Scene& s, File f, size_t p, size_t end, size_t count) {

    size_t settings = f.u32(8);
    int scale = settings == f.u32(12) ? 4096 : f.i16(settings + 0x10e);
    int healthScale = settings == f.u32(12) ? 4096 : f.i16(settings + 0x10c);
    require(healthScale >= 0 && scale >= 0, "Invalid pickup respawn scale");
    // PickupSpawn follows the 12-byte MapSpawn header. Linked pickups
    // stay hidden until the corresponding destructible has been released.
    for (size_t i = 0; i < count; i++) {
        require(p + 12 <= end, "Missing map spawn");
        auto size = f.u16(p + 10);
        require(size >= 12 && p + size <= end, "Invalid map spawn");
        if (f.u8(p) == 2) {
            require(size >= 20, "Truncated pickup");
            auto kind = f.u8(p + 12);
            if (kind < 16) {
                int factor = f.u8(p + 13);
                int seconds = ((kind == 0 || kind == 15 ? healthScale : scale) * factor + 2048) >> 12;
                s.pickupSpawns.push_back({f.point(p + 4), factor == 255 ? -1 : seconds * 30, kind,
                                          std::max(1, int(f.u8(p + 14))), int32_t(f.u32(p + 16))});
            }
        }
        p += size;
    }
    const size_t geometry = f.u32(20);
    if (geometry == f.u32(24))
        return;
    for (size_t kind = 0; kind < s.pickupRanges.size(); ++kind) {
        const size_t model = geometry + kind * 8;
        auto& range = s.pickupRanges[kind];
        range.first = s.pickupModels.size();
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
            emit(s.pickupModels, v, code == 0x38);
        }
        range.count = s.pickupModels.size() - range.first;
    }
}
} // namespace tm3
