#include "assets/mesh.hpp"
namespace tm3 {
// TerrainSpriteFrames and TerrainRenderData are the last two TER sections.
// Resolve the offsets relative to each section's local texture table.
void loadEffects(Scene& s, const Bytes& bytes) {
    File f{bytes};
    size_t frames = f.u32(24), models = f.u32(28);
    if (frames == models)
        return;
    require(frames + 628 <= models && models + 924 <= bytes.size(), "Invalid terrain effect tables");
    for (size_t i = 0; i < s.effects.size(); ++i) {
        auto set = frames + i * 104;
        auto n = f.u16(set);
        require(n <= 24, "Invalid sprite sequence");
        for (size_t j = 0; j < n; ++j) {
            size_t p = frames + 628 + f.u32(set + 8 + 4 * j);
            require(p + 12 <= models, "Invalid effect texture");
            s.effects[i].push_back({f.uv(p), f.uv(p + 10) - f.uv(p) + glm::vec2(1),
                                    f.u16(p + 6) | (uint32_t(f.u16(p + 2)) << 16)});
        }
    }
    size_t faces = models + 924, points = faces + 12ull * f.u32(models + 904);
    size_t textures = points + 8ull * f.u32(models + 908);
    require(textures <= bytes.size(), "Invalid projectile geometry");
    // TerrainRenderData has its own frame sets following the nine models.
    for (size_t i = 0; i < s.effectSprites.size(); ++i) {
        auto set = models + 9 * 8 + i * 104;
        size_t count = f.u16(set);
        require(count <= 24, "Invalid model texture sequence");
        if (!count)
            continue;
        s.effectSizes[i] = {f.u16(set + 2), f.u16(set + 4)};
        for (size_t j = 0; j < count; ++j) {
            size_t t = textures + f.u32(set + 8 + 4 * j);
            require(t + 12 <= bytes.size(), "Invalid model texture");
            s.effectSprites[i].push_back({f.uv(t), f.uv(t + 10) - f.uv(t) + glm::vec2(1),
                                          f.u16(t + 6) | (uint32_t(f.u16(t + 2)) << 16)});
        }
    }
    for (size_t i = 0; i < s.effectModels.size(); ++i) {
        auto model = models + 8 * i;
        size_t count = f.u8(model + 1), first = f.u16(model + 2), p = faces + f.u32(model + 4);
        require(p + count * 12 <= points, "Invalid effect faces");
        for (size_t j = 0; j < count; ++j, p += 12) {
            bool quad = f.u8(p + 3) == 0x2c;
            size_t t = textures + f.u32(p + 8);
            Polygon poly{};
            for (int k = 0; k < (quad ? 4 : 3); ++k) {
                auto v = first + f.u8(p + 4 + k);
                require(v < f.u32(models + 908), "Invalid projectile vertex");
                poly[k] = textured(f, f.point(points + 8 * v), p, t, k);
                poly[k].color = vec3(f.u8(p) / 128.f);
            }
            emit(s.effectModels[i], poly, quad);
        }
    }
}
} // namespace tm3
