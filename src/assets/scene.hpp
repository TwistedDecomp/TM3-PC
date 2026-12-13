#pragma once
#include "assets/disc.hpp"
#include "assets/navigation.hpp"
#include "assets/vab.hpp"
#include "assets/vehicle.hpp"
#include <array>
#include <bitset>
#include <glm/glm.hpp>

namespace tm3 {
using glm::vec3;
inline constexpr std::array worlds{"HOLLYWD", "WASH",  "HANGAR18", "NPOLE",    "LONDON",  "TOKYO",
                                   "EGYPT",   "BLIMP", "MENU",     "CKSHOUSE", "WAREHOUS"};
inline constexpr std::array cars{"WARTHOG", "AUGER",  "AXEL",    "CLUBKID", "FIRE",     "FPOWER",
                                 "GRIMM",   "HAMMER", "MINION",  "OUTLAW",  "PRIMEVAL", "RDKILL",
                                 "SPECTRE", "SWEET",  "THUMPER", "DARKSIDE"};

struct Vertex {
    vec3 position;
    glm::vec2 uv;
    vec3 color;
    // Low 16 bits = texture page, high 16 = CLUT. All ones for solid colors.
    uint32_t texture;
};
using Mesh = std::vector<Vertex>;
struct Face {
    vec3 normal;
    std::array<vec3, 4> vertices;
    int count;
    uint8_t surface = 0;
    int entry = -1;
    // A face can disappear with a frame but reject damage (entry == -1).
    int frameOwner = -1;
    unsigned frame = 0;
    uint16_t material = 0;
};
// The TER's combat traces use the original integer plane and directed
// edges. Keep them separate from the floating-point driving probes.
struct CollisionGrid {
    struct Plane {
        glm::ivec3 normal;
        std::array<glm::ivec3, 4> edges{};
    };
    struct Cell {
        uint16_t first = 0;
        uint8_t count = 0;
    };
    std::vector<Cell> cells;
    std::vector<Plane> planes;
    std::vector<int> indices;
    uint16_t boundaryMaterial = 0;
};
struct MapTarget {
    vec3 position;
    uint8_t kind, entry;
};
struct Spawn {
    vec3 position, direction;
};
struct Part {
    size_t first, count;
    vec3 pivot;
    int kind;
    vec3 origin{};
};
struct MeshRange {
    size_t first = 0, count = 0;
};
struct PickupSpawn {
    vec3 position;
    int respawnTicks;
    uint8_t kind = 14;
    int amount = 1;
    int entry = -1;
    bool health() const { return kind == 0 || kind == 15; }
};
struct Sprite {
    glm::vec2 uv, size;
    uint32_t texture;
};
// TER quads store UVs in vertex order. A rotated texture cannot be
// reconstructed from its first and last corners.
struct QuadTexture {
    std::array<glm::vec2, 4> uv{};
    uint32_t texture = ~0u;
};
struct WheelSprite {
    int surface = 0, delay = 0, firstSound = 0, soundCount = 0;
    std::vector<QuadTexture> frames;
};
struct ObjectFrame {
    int threshold = 0;
    bool fragments = false;
    MeshRange range;
};
struct Breakable {
    std::array<ObjectFrame, 4> frames{};
    unsigned state = 0, count = 2;
    int damage = 0;
    const ObjectFrame& current() const { return frames[state]; }
    bool destroyed() const { return state + 1 >= count; }
    void reset() {
        state = 0;
        damage = 0;
    }
};
struct Portal {
    vec3 origin, destination, forward;
    float radius;
};
struct Billboard {
    vec3 position;
    glm::vec2 size;
    int phaseStep, blend;
    QuadTexture sprite;
};
struct ModelBounds {
    vec3 low{}, high{};
    vec3 size() const { return high - low; }
};
struct CarModel {
    std::string name;
    Sample specialSound;
    int specialLimit = 5, regenSeconds = 60;
    std::vector<uint16_t> vram;
    Mesh car;
    std::array<vec3, 3> mounts{};
    vec3 extent{}, radarColor{};
    ModelBounds bounds;
    ModelBounds collisionBox() const {
        if (bounds.low == bounds.high)
            return {{-extent.x, 0, -extent.z}, extent};
        return bounds;
    }
    std::vector<Part> parts, damagedParts;
    DriveSettings vehicle;
};
struct Scene {
    std::vector<CarModel> models{1};
    Navigation navigation;
    std::vector<uint16_t> vram = std::vector<uint16_t>(1024 * 512);
    Mesh terrain, sky, pickupModels;
    std::array<Mesh, 9> effectModels;
    std::array<std::vector<QuadTexture>, 6> effects;
    std::array<MeshRange, 17> pickupRanges{};
    std::array<std::vector<QuadTexture>, 8> effectSprites;
    std::array<glm::vec2, 8> effectSizes{};
    Sprite hudPanel{}, hudRight{}, hudRadar{}, hudDigits{}, hudSmall{};
    std::vector<PickupSpawn> pickupSpawns;
    // 64x64 cells of 4x4 packed light samples.
    std::array<uint16_t, 256 * 64> lighting{};
    int shadeAt(vec3 position) const;
    vec3 horizon{50, 54, 55};
    std::vector<Face> collision;
    CollisionGrid grid;
    std::bitset<64 * 64> missingTiles;
    uint8_t boundarySurface = 7;
    std::vector<WheelSprite> wheelSprites; // indexed by TER material
    std::vector<Breakable> objects;
    std::vector<Portal> portals;
    std::vector<Billboard> billboards;
    size_t fixedVertices = 0;
    std::vector<Spawn> spawns;
    std::vector<MapTarget> targets;
    Mesh radarDish;
    vec3 radarPivot{}, beamTint{};
};
Scene loadScene(Disc& disc, size_t world, size_t car, bool battle = false);
void loadEffects(Scene&, const Bytes&);
void loadTerrain(Scene&, const Bytes&);
void loadCar(CarModel&, const Bytes&, const std::string& name);
} // namespace tm3
