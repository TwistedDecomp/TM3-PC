#include "assets/placements.hpp"
#include "assets/mesh.hpp"
#include <algorithm>

namespace tm3 {
void loadPlacements(Scene& s, File f, size_t p, size_t end, size_t count) {

    size_t settings = f.u32(8);
    if (settings != f.u32(12))
        s.beamTint = f.rgb(settings + 21);
    auto textureOffset = [&](uint32_t addr) {
        if (addr >= 0x1f800340 && addr < 0x1f800400) {
            size_t h = f.u32(0) + 0x2810;
            return h + 44 + 56 * f.u16(h) + (addr - 0x1f800340) / 24 * 24;
        }
        return size_t(f.u32(0)) + addr;
    };
    int scale = settings == f.u32(12) ? 4096 : f.i16(settings + 0x10e);
    int healthScale = settings == f.u32(12) ? 4096 : f.i16(settings + 0x10c);
    require(healthScale >= 0 && scale >= 0, "Invalid pickup respawn scale");
    // PickupSpawn follows the 12-byte MapSpawn header. Linked pickups
    // stay hidden until the corresponding destructible has been released.
    for (size_t i = 0; i < count; i++) {
        require(p + 12 <= end, "Missing map spawn");
        auto size = f.u16(p + 10);
        require(size >= 12 && p + size <= end, "Invalid map spawn");
        auto type = f.u8(p);
        if (type == 7) {
            require(size >= 28, "Invalid transform trigger");
            s.portals.push_back({f.point(p + 4), f.point(p + 12), f.point(p + 20), float(f.u16(p + 2))});
        } else if (type == 11 && size >= 56 && f.u8(p + 46) < 2) {
            size_t tex = textureOffset(f.u32(p + 52));
            auto a = f.point(p + 12);
            glm::vec2 span{glm::distance(a, f.point(p + 20)), glm::distance(a, f.point(p + 28))};
            auto uv = f.uv(tex);
            Sprite sprite{uv, f.uv(tex + 10) - uv + glm::vec2(1),
                          f.u16(tex + 6) | (uint32_t(f.u16(tex + 2)) << 16)};
            s.billboards.push_back(
                {f.point(p + 4), span, f.u8(p + 46) == 1 ? f.u8(p + 47) : 0, f.i16(p + 44), sprite});
        } else if (type == 23 && size >= 28 && f.u8(p + 26) == 1) {
            // Mode 1 GridEntityConfig holds the steerable dish in Tokyo.
            s.radarPivot = f.point(p + 4);
            auto n = f.u8(p + 27);
            require(28 + 52 * n <= size, "Truncated radar mesh");
            for (int j = 0; j < n; ++j) {
                auto face = p + 28 + j * 52;
                bool quad = f.u8(face + 35) == 0x3c;
                require(quad || f.u8(face + 35) == 0x34, "Invalid radar polygon");
                auto tex = textureOffset(f.u32(face + 48));
                Polygon poly{};
                for (int k = 0; k < (quad ? 4 : 3); ++k)
                    poly[k] = textured(f, f.point(face + k * 8), face + 32 + 4 * k, tex, k);
                emit(s.radarDish, poly, quad);
            }
        } else if (type == 2) {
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
