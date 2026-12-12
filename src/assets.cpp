#include "assets.hpp"
#include <algorithm>
#include <stdexcept>

namespace tm3 {
namespace {
void require(bool ok, const char* reason) {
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
    vec3 point(size_t p) const { return vec3(i16(p), -i16(p + 2), -i16(p + 4)); }
    vec3 rgb(size_t p) const { return vec3(u8(p), u8(p + 1), u8(p + 2)); }
    glm::vec2 uv(size_t p) const { return {u8(p), u8(p + 1)}; }
};

void upload(Scene& scene, File f, size_t p) {
    size_t x = f.u16(p), y = f.u16(p + 2), w = f.u16(p + 4), h = f.u16(p + 6);
    require(w && h && x + w <= 1024 && y + h <= 512, "Invalid VRAM rectangle");
    f.check(p + 8, w * h * 2);
    for (size_t row = 0; row < h; ++row)
        for (size_t i = 0; i < w; ++i)
            scene.vram[(y + row) * 1024 + x + i] = f.u16(p + 8 + 2 * (row * w + i));
}

using Polygon = std::array<Vertex, 4>;
void emit(Mesh& mesh, const Polygon& v, bool quad) {
    mesh.insert(mesh.end(), {v[0], v[1], v[2]});
    if (quad)
        mesh.insert(mesh.end(), {v[1], v[3], v[2]});
}

Vertex textured(File f, vec3 position, size_t rgb, size_t tex, int i) {
    static constexpr int deltas[]{0, 4, 8, 10};
    uint32_t key = f.u16(tex + 6) | uint32_t(f.u16(tex + 2)) << 16;
    return {position, f.uv(tex + deltas[i]), f.rgb(rgb) / 128.f, key};
}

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

void collision(Scene& s, File f, size_t p, size_t count) {
    for (size_t i = 0; i < count; i++, p += 76) {
        if (!f.u16(p + 50))
            continue;
        Face face{};
        face.count = f.u16(p + 18);
        require(face.count == 3 || face.count == 4, "Invalid collision polygon");
        vec3 n{float(int32_t(f.u32(p))), -float(int32_t(f.u32(p + 4))), -float(int32_t(f.u32(p + 8)))};
        if (glm::dot(n, n) == 0)
            continue;
        face.normal = glm::normalize(n);
        for (int k = 0; k < face.count; k++)
            face.vertices[k] = f.point(p + 12 + 8 * k);
        s.collision.push_back(face);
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
    require(stream < end, "Invalid terrain layout");
    collision(s, f, faces, f.u16(h + 10));
    for (int i = 0; i < 4096; i++) {
        unsigned tile = f.u16(base + 2 * i);
        if (tile == 0xffff)
            continue;
        require(tile < count, "Invalid lighting tile");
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
            if (f.u8(p + (smooth ? 19 : 10))) {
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
                emit(s.terrain, v, quad);
            }
            p += size;
        }
    }
    require(!s.terrain.empty() && !s.spawns.empty() && !s.collision.empty(), "Incomplete world");
    background(s, f, f.u32(16), f.u32(20));
}

void loadCar(Scene& s, const Bytes& bytes, const std::string& name) {
    File f{bytes};
    size_t settings = f.u32(0), high = f.u32(4), medium = f.u32(8);
    s.baseTorque = int32_t(f.u32(settings + 20));
    s.initialTorque = int32_t(f.u32(settings + 24));
    upload(s, f, f.u32(16));
    size_t list = high + f.u32(high), parts = list + 36;
    size_t np = f.u32(list), nf = f.u32(list + 4), nv = f.u32(list + 8);
    size_t faces = parts + np * 24, points = faces + nf * 20;
    require(points + nv * 8 <= medium && medium <= bytes.size(), "Invalid CAR model");
    for (size_t i = 0; i < np; i++) {
        size_t p = parts + 24 * i;
        int kind = int8_t(f.u8(p + 23));
        if (kind == 5 && (name == "SWEET" || name == "OUTLAW"))
            continue;
        vec3 pivot = f.u8(p + 22) ? f.point(p + 16) : vec3(0);
        size_t first = f.u16(p), count = f.u16(p + 2), start = f.u16(p + 4), n = f.u16(p + 6);
        require(first + count <= nf && start + n <= nv, "Invalid CAR part");
        size_t begin = s.car.size();
        for (size_t j = first; j < first + count; j++) {
            size_t face = faces + j * 20;
            unsigned code = f.u8(face + 3) & 0x7f;
            if (code != 0x24 && code != 0x2c)
                continue;
            Polygon v{};
            for (int k = 0; k < (code == 0x24 ? 3 : 4); k++) {
                size_t local = f.u8(face + 16 + k);
                require(local < n, "Invalid CAR vertex");
                auto pos = f.point(points + (start + local) * 8);
                v[k] = textured(f, pos, face, face + 4, k);
                v[k].color = vec3(1);
                s.extent = glm::max(s.extent, glm::abs(pos + pivot));
            }
            emit(s.car, v, code == 0x2c);
        }
        if (kind == 0 && pivot.y > 0)
            s.wheelRadius = pivot.y;
        if ((name == "MINION" || name == "DARKSIDE") && kind >= 4)
            kind = 2;
        s.parts.push_back({begin, s.car.size() - begin, pivot, kind});
    }
    require(!s.car.empty(), "Empty CAR model");
}

Scene loadScene(Disc& disc, size_t world, size_t car) {
    Scene s;
    std::string path = std::string("WORLDS/") + worlds.at(world);
    auto image = disc.read(path + ".IMG");
    File f{image};
    upload(s, f, f.u32(0));
    if (f.u32(4) != f.u32(8))
        upload(s, f, f.u32(4));
    upload(s, f, f.u32(8));
    loadTerrain(s, disc.read(path + ".TER"));
    loadCar(s, disc.read(std::string("CARS/") + cars.at(car) + ".CAR"), cars.at(car));
    return s;
}
} // namespace tm3
