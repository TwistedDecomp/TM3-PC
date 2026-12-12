#include "game/battle/fixed.hpp"
#include "game/collision.hpp"

namespace tm3 {
namespace {
using glm::ivec3;
int64_t dot(ivec3 a, ivec3 b) { return int64_t(a.x) * b.x + int64_t(a.y) * b.y + int64_t(a.z) * b.z; }
ivec3 narrow(ivec3 v) { return {int16_t(v.x), int16_t(v.y), int16_t(v.z)}; }

// intersectSegmentWithFace performs the 64-bit plane test first. The GTE
// checks each edge using signed 16-bit vertex offsets before division.
int fraction(const Face& face, const CollisionGrid::Plane& plane, ivec3 start, ivec3 end) {
    auto den = dot(end - start, plane.normal);
    if (den >= 0)
        return -1;
    auto num = dot(consoleVector(face.vertices[0]) - start, plane.normal);
    if (num < den || num > 0)
        return -1;
    for (int i = 0; i < face.count; ++i) {
        auto p = consoleVector(face.vertices[i]);
        auto a = narrow(end - p), b = narrow(start - p);
        ivec3 cross{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
        if (dot(cross, plane.edges[i]) < 0)
            return -1;
    }
    return int(num * 4096 / den);
}

glm::ivec2 cellAt(ivec3 p) { return {(p.x >> 10) + 32, (p.z >> 10) + 32}; }
bool inside(glm::ivec2 cell) { return unsigned(cell.x) < 64 && unsigned(cell.y) < 64; }
bool occupied(const Scene& scene, glm::ivec2 cell) {
    return inside(cell) && !scene.missingTiles[cell.y * 64 + cell.x];
}
} // namespace

bool outsideMap(const Scene& scene, vec3 point) {
    return !occupied(scene, cellAt(consoleVector(point)));
}

bool areaOverlap(const Scene& scene, ivec3 center, int radius, ivec3 pivot, int carRadius,
                 std::optional<int> cornerY) {
    auto carCell = cellAt(pivot);
    if (!occupied(scene, carCell))
        return false;
    auto overlaps = [&](ivec3 at, int extent) {
        auto delta = narrow(pivot - at);
        int reach = extent + carRadius;
        return dot(delta, delta) < int64_t(reach) * reach;
    };
    // checkEntityPairCollision retests the real sphere after a corner hit.
    // Reject that miss first so no proxy can extend the damage radius.
    if (!overlaps(center, radius))
        return false;
    auto nearby = [&](ivec3 at) {
        auto cell = cellAt(at);
        auto gap = glm::abs(cell - carCell);
        return gap.x <= 1 && gap.y <= 1 && occupied(scene, cell);
    };
    if (nearby(center))
        return true;
    if (!cornerY)
        return false;
    // spawnCollisionCorners places a proxy one tile away on each diagonal.
    for (int dx : {-1024, 1024})
        for (int dz : {-1024, 1024}) {
            auto corner = narrow({center.x + dx, *cornerY, center.z + dz});
            if (nearby(corner) && overlaps(corner, 0xb85))
                return true;
        }
    return false;
}

Hit traceMapSegment(const Scene& scene, vec3 from, vec3 to) {
    auto start = consoleVector(from), end = consoleVector(to);
    int best = 4097;
    Hit hit;
    auto consider = [&](int index, const CollisionGrid::Plane& plane) {
        const auto& face = scene.collision[index];
        if (face.frameOwner >= 0 && scene.objects[face.frameOwner].state != face.frame)
            return;
        int t = fraction(face, plane, start, end);
        if (t < 0 || t >= best)
            return;
        best = t;
        auto normal = direction32(plane.normal, length32(plane.normal));
        hit = {t / 4096.f, worldVector(normal) / 4096.f, true, face.surface, face.entry, face.material};
    };

    const auto& grid = scene.grid;
    if (grid.cells.empty()) {
        // Synthetic scenes have polygons without TER tile records.
        for (size_t i = 0; i < scene.collision.size(); ++i) {
            const auto& face = scene.collision[i];
            CollisionGrid::Plane plane{consoleVector(face.normal * 4096.f)};
            for (int j = 0; j < face.count; ++j)
                plane.edges[j] = consoleVector(face.vertices[(j + 1) % face.count] - face.vertices[j]);
            consider(int(i), plane);
        }
    } else {
        // map_segment_collision.c scans columns first, toward the end
        // tile on both axes. The first face wins an equal Q12 fraction.
        auto a = cellAt(start), b = cellAt(end);
        int dx = a.x <= b.x ? 1 : -1, dz = a.y <= b.y ? 1 : -1;
        for (int x = a.x; x != b.x + dx; x += dx) {
            for (int z = a.y; z != b.y + dz; z += dz) {
                if (!inside({x, z}))
                    continue;
                auto cell = grid.cells[z * 64 + x];
                for (int i = 0; i < cell.count; ++i) {
                    int index = grid.indices[cell.first + i];
                    if (index >= 0)
                        consider(index, grid.planes[index]);
                }
            }
        }
    }
    if (!hit.found && (outsideMap(scene, to) || std::abs(end.y) > 0x4000))
        return {0, {}, true, scene.boundarySurface, -1, grid.boundaryMaterial};
    return hit;
}

glm::ivec3 mapContact(glm::ivec3 start, glm::ivec3 end, const Hit& hit) {
    return start + (((end - start) * int(hit.fraction * 4096) + 2048) >> 12);
}

float groundHeight(const Scene& scene, vec3 from) {
    // traceMapGroundHeight truncates the interpolated height in console axes.
    auto start = consoleVector(from);
    auto hit = traceMapSegment(scene, from, {from.x, -16384, from.z});
    int height = start.y + (((16384 - start.y) * int(hit.fraction * 4096)) >> 12);
    return float(-height);
}
} // namespace tm3
