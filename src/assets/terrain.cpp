#include "assets/mesh.hpp"
#include "assets/placements.hpp"
namespace tm3 {
namespace {
void background(Scene& s, File f, size_t p, size_t end) {
    if (p == end)
        return;
    vec3 clear = f.rgb(p + 4);
    if (clear != vec3(0))
        s.horizon = clear;
    size_t record = p + 8;
    // Each background record stores four copies of its GPU packet.
    for (int type = 0; type < 3; type++) {
        constexpr int stride[]{176, 128, 196};
        for (unsigned j = 0; j < f.u8(p + type); j++, record += stride[type]) {
            require(record + stride[type] <= end, "Invalid background record");
            size_t packet = record + 32;
            Polygon v{};
            for (int k = 0; k < 4; k++) {
                v[k].position = f.point(record + 8 * k);
                v[k].color = f.rgb(packet + 4 + (type == 0 ? 8 * k : 0)) / (type == 2 ? 128.f : 255.f);
                v[k].texture = ~0u;
                if (type == 2) {
                    // Raw (0x2d) background packets ignore their zero modulation color.
                    if (f.u8(packet + 7) & 1)
                        v[k].color = vec3(1);
                    v[k].texture = f.u16(packet + 22) | uint32_t(f.u16(packet + 14)) << 16;
                    v[k].uv = f.uv(packet + 12 + 8 * k);
                }
            }
            emit(s.sky, v, true);
        }
    }
}

size_t packetSize(unsigned code) {
    switch (code) {
    case 0x24:
    case 0x2c:
        return 16;
    case 0x34:
    case 0x3c:
        return 24;
    default:
        throw std::runtime_error("Unknown terrain packet");
    }
}

struct FrameRef {
    int object = -1;
    unsigned state = 0;
};
void collision(Scene& s, File f, size_t p, const std::vector<FrameRef>& frames, size_t materials,
               size_t materialCount, size_t indexCount) {
    auto& grid = s.grid;
    grid.boundaryMaterial = uint16_t(materialCount - 1);
    size_t indices = p - 2 * indexCount;
    std::vector<int> remap(frames.size(), -1);
    for (size_t i = 0; i < frames.size(); i++, p += 76) {
        if (frames[i].object < 0 && !f.u16(p + 50))
            continue;
        Face face{};
        face.frameOwner = frames[i].object;
        face.frame = frames[i].state;
        face.count = f.u16(p + 18);
        int entry = f.i16(p + 34);
        if (size_t(entry) < s.objects.size())
            face.entry = entry;
        require(face.count == 3 || face.count == 4, "Invalid collision polygon");
        CollisionGrid::Plane plane;
        plane.normal = {int32_t(f.u32(p)), int32_t(f.u32(p + 4)), int32_t(f.u32(p + 8))};
        vec3 n = vec3(plane.normal) * vec3(1, -1, -1);
        if (glm::dot(n, n) == 0)
            continue;
        const size_t material = f.u16(p + 26);
        require(material < materialCount, "Invalid collision material");
        face.material = material;
        face.surface = f.u8(materials + 32 * material);
        require(face.surface <= 8, "Invalid surface kind");
        face.normal = glm::normalize(n);
        for (int k = 0; k < face.count; k++) {
            face.vertices[k] = f.point(p + 12 + 8 * k);
            size_t edge = p + 44 + 8 * k;
            plane.edges[k] = {f.i16(edge), f.i16(edge + 2), f.i16(edge + 4)};
        }
        remap[i] = int(s.collision.size());
        grid.planes.push_back(plane);
        s.collision.push_back(face);
    }
    for (size_t i = 0; i < indexCount; ++i) {
        auto index = f.u16(indices + 2 * i);
        require(index < remap.size(), "Invalid tile collision index");
        grid.indices.push_back(remap[index]);
    }
}
} // namespace

int Scene::shadeAt(vec3 pos) const {
    int x = int(pos.x) + 32768, z = int(-pos.z) + 32768;
    if (x < 0 || z < 0 || x >= 65536 || z >= 65536)
        return 0;
    auto row = lighting[(z >> 8) * 64 + (x >> 10)];
    return (row >> ((x >> 6) & 12)) & 15;
}

void loadTerrain(Scene& s, const Bytes& bytes) {
    File f{bytes};
    const size_t base = f.u32(0), end = f.u32(4), h = base + 0x2810;
    require(end <= bytes.size() && h + 44 <= end, "Invalid tile map");
    for (unsigned i = 0; i < 64; i++) {
        size_t p = base + 0x2000 + 16 * i;
        auto pos = f.point(p), dir = f.point(p + 8);
        if ((pos.x || pos.z) && (dir.x || dir.z))
            s.spawns.push_back({pos, dir});
    }

    for (unsigned i = 0; i < 128; ++i) {
        size_t point = base + 0x2400 + 8 * i;
        auto kind = f.u8(point + 6);
        if (!kind)
            break;
        s.targets.push_back({f.point(point), kind, f.u8(point + 7)});
    }

    // rebaseTileMap: walk variable-length sections in their on-disc order.
    size_t cells = h + 44, count = f.u16(h), packets = f.u16(h + 2), vertices = f.u32(h + 4);
    size_t objects = cells + 56 * count;
    size_t spawnRecords = objects + 24 * f.u16(h + 12);
    size_t offsets = spawnRecords + f.u32(h + 20);
    size_t entries = offsets + 4ull * f.u32(h + 28);
    size_t faces = entries + 316ull * f.u32(h + 24) + 2 * f.u16(h + 8);
    size_t animations = faces + 76 * f.u16(h + 10);
    size_t materials = animations + f.u16(h + 34) + f.u32(h + 36);
    size_t stream = materials + 32 * f.u16(h + 14);
    require(stream < end && f.u16(h + 14), "Invalid terrain layout");
    // traceMapSegment uses the last material for a missing end tile.
    s.boundarySurface = f.u8(stream - 32);
    s.wheelSprites.resize(f.u16(h + 14));
    // prepareTerrain puts MapSpriteFrame records after the 25 gameplay
    // texture placements. MapEffectEntry selects a sequence per material.
    for (size_t i = 0; i < s.wheelSprites.size(); ++i) {
        auto p = materials + 32 * i;
        if (!f.u8(p + 18))
            continue;
        auto& spray = s.wheelSprites[i];
        spray.surface = f.u8(p);
        int first = int8_t(f.u8(p + 20)), count = int8_t(f.u8(p + 21));
        spray.delay = f.u8(p + 22);
        spray.firstSound = int8_t(f.u8(p + 23));
        spray.soundCount = int8_t(f.u8(p + 24));
        require(first >= 0 && count > 0 && end + 8 * (25 + first + count) <= f.u32(8),
                "Invalid wheel sprite sequence");
        require(spray.soundCount <= 0 || spray.firstSound >= 0, "Invalid wheel sprite sound");
        for (int j = 0; j < count; ++j) {
            auto frame = end + 8 * (25 + first + j);
            auto a = f.uv(frame), b = f.uv(frame + 4);
            auto texture = f.u16(frame + 6) | (uint32_t(f.u16(frame + 2)) << 16);
            spray.frames.push_back({{a, {b.x, a.y}, {a.x, b.y}, b}, texture});
        }
    }
    // MapFrame packet lists refer to offsets within the terrain stream.
    // The enabled flag in the terrain stream describes the initial frame
    // only. Keep later packets and collision faces for damage transitions.
    s.objects.resize(f.u32(h + 24));
    std::vector<std::array<Mesh, 4>> stages(s.objects.size());
    std::map<size_t, FrameRef> owner;
    std::vector<FrameRef> faceFrames(f.u16(h + 10));
    for (size_t i = 0; i < s.objects.size(); ++i) {
        size_t entry = entries + 316 * i;
        auto& obj = s.objects[i];
        obj.count = f.u8(entry);
        require(obj.count && obj.count <= obj.frames.size(), "Invalid object state count");
        for (unsigned k = 0; k < obj.count; ++k) {
            auto frame = entry + 8 + 72 * k;
            auto& stage = obj.frames[k];
            stage.threshold = f.i16(frame);
            stage.fragments = f.u8(frame + 4) != 0;
            size_t first = f.u32(frame + 56), count = f.u32(frame + 60);
            require(!count || first + count <= f.u32(h + 28), "Invalid destructible packet list");
            for (size_t j = first; j < first + count; ++j)
                owner[stream + f.u32(offsets + 4 * j)] = {int(i), k};
            first = f.u32(frame + 64);
            count = f.u32(frame + 68);
            require(!count || first + count <= faceFrames.size(),
                    "Invalid destructible collision range");
            for (size_t j = first; j < first + count; ++j)
                faceFrames[j] = {int(i), k};
        }
    }
    collision(s, f, faces, faceFrames, materials, f.u16(h + 14), f.u16(h + 8));
    loadPlacements(s, f, spawnRecords, offsets, f.u32(h + 16));
    auto sprite = [&](int index) {
        size_t p = end + index * 8;
        return Sprite{f.uv(p), f.uv(p + 4) - f.uv(p) + glm::vec2(1),
                      f.u16(p + 6) | (uint32_t(f.u16(p + 2)) << 16)};
    };
    s.hudDigits = sprite(1);
    s.hudSmall = sprite(4);
    s.hudRight = sprite(6);
    s.hudPanel = sprite(7);
    s.hudRadar = sprite(8);
    s.grid.cells.resize(4096);
    for (int i = 0; i < 4096; i++) {
        unsigned tile = f.u16(base + 2 * i);
        s.missingTiles[i] = tile == 0xffff;
        if (tile == 0xffff)
            continue;
        require(tile < count, "Invalid lighting tile");
        size_t record = cells + tile * 56;
        auto& cell = s.grid.cells[i];
        cell = {f.u16(record + 10), f.u8(record + 9)};
        require(size_t(cell.first) + cell.count <= s.grid.indices.size(), "Invalid tile collision span");
        for (int j = 0; j < 4; j++)
            s.lighting[(i / 64 * 4 + j) * 64 + i % 64] = f.u16(cells + tile * 56 + j * 2);
    }
    size_t points = stream;
    for (size_t i = 0; i < packets; i++)
        points += packetSize(f.u8(points + 3));
    require(points + 8 * vertices <= end, "Invalid vertex table");

    // Use the near-detail group throughout to avoid overlapping LOD surfaces.
    size_t visited = 0;
    for (size_t i = 0; i < count; i++) {
        size_t g = cells + i * 56 + 40;
        if (!f.u8(g + 1))
            g += 8;
        size_t first = f.u16(g + 2), p = stream + f.u32(g + 4);
        for (int j = 0; j < f.u8(g + 1); j++) {
            uint8_t code = f.u8(p + 3);
            size_t size = packetSize(code);
            require(p + size <= points && ++visited <= packets, "Invalid packet group");
            bool smooth = size == 24, quad = code & 8;
            auto it = owner.find(p);
            if (it != owner.end() || f.u8(p + (smooth ? 19 : 10))) {
                size_t addr = f.u32(p + size - 4);
                size_t tex = base + addr;
                // First eight texture records reside in scratchpad at runtime.
                if (addr >= 0x1f800340 && addr < 0x1f800400)
                    tex = objects + ((addr - 0x1f800340) / 24) * 24;
                require(tex >= objects && tex + 24 <= spawnRecords, "Invalid terrain texture");
                Polygon v{};
                for (int k = 0; k < (quad ? 4 : 3); k++) {
                    size_t local = f.u8(p + 4 + k);
                    require(local < f.u8(g) && first + local < vertices, "Invalid terrain vertex");
                    auto pos = f.point(points + (first + local) * 8);
                    size_t color = smooth && k ? p + 4 + 4 * k : p;
                    v[k] = textured(f, pos, color, tex, k);
                }
                auto& mesh = it == owner.end() ? s.terrain : stages[it->second.object][it->second.state];
                emit(mesh, v, quad);
            }
            p += size;
        }
    }
    s.fixedVertices = s.terrain.size();
    for (size_t i = 0; i < s.objects.size(); ++i) {
        for (unsigned k = 0; k < s.objects[i].count; ++k) {
            auto& mesh = stages[i][k];
            s.objects[i].frames[k].range = {s.terrain.size(), mesh.size()};
            s.terrain.insert(s.terrain.end(), mesh.begin(), mesh.end());
        }
    }
    require(!s.terrain.empty() && !s.spawns.empty() && !s.collision.empty(), "Incomplete world");
    background(s, f, f.u32(16), f.u32(20));
}

} // namespace tm3
