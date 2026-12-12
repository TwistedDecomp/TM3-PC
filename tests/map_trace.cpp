#include "game/collision.hpp"
#include "test.hpp"
using namespace tm3;

void testMapTrace() {
    Scene s;
    auto& grid = s.grid;
    grid.cells.resize(4096);
    grid.boundaryMaterial = 13;
    // The first two triangles overlap in the same tile. Store the edges in
    // console axes at a different scale from the vertex differences.
    auto triangle = [&](float height, int entry) {
        s.collision.push_back(
            {{0, 1, 0}, {{{0, height, 0}, {2048, height, 0}, {0, height, -2048}}}, 3, 0, entry});
        grid.planes.push_back({{0, -1048576, 0}, {{{1, 0, 0}, {-1, 0, 1}, {0, 0, -1}}}});
    };
    triangle(0, 0);
    triangle(1, 1);
    triangle(100, 2);
    constexpr int first = 32 * 64 + 32;
    grid.indices = {-1, 0, 1, 2};
    grid.cells[first] = {0, 3};
    auto across = [&](float x) { return traceMapSegment(s, {x, 10001, -512}, {x, -9999, -512}); };
    auto hit = across(512);
    expect(hit.entry == 0 && hit.fraction == .5f && hit.normal == vec3(0, 1, 0),
           "wide plane products, Q12 tie in tile order and unlisted face excluded");
    grid.cells[first].count = 4;
    expect(across(512).entry == 2, "closer face replaces an earlier hit");
    s.objects.resize(1);
    s.collision[2].frameOwner = 0;
    s.objects.front().state = 1;
    expect(across(512).entry == 0, "inactive object face skipped");
    grid.cells[first + 1] = {2, 1};
    expect(across(1536).entry == 1 && !across(1537).found, "edge included before division");
    expect(!traceMapSegment(s, {512, -100, -512}, {512, 100, -512}).found, "one-sided terrain");

    // Only the two off-diagonal tiles contain faces. Reversing horizontal
    // travel reverses their order even when the row indices are unchanged.
    grid.cells[first] = {};
    grid.cells[first + 64] = {1, 1};
    expect(traceMapSegment(s, {0, 10001, 0}, {2046, -9999, -2046}).entry == 0 &&
               traceMapSegment(s, {2046, 10001, 0}, {0, -9999, -2046}).entry == 1,
           "column traversal follows the direction of the shot");
    grid.cells[first] = {1, 1};
    expect(groundHeight(s, {100, 120, -100}) == 4, "ground height truncates in console coordinates");
    expect(mapContact({}, {1, -1, -3}, hit) == glm::ivec3(1, 0, -1),
           "impact rounds ties toward positive console axes");

    grid.cells[first + 1] = {};
    s.missingTiles.set(first + 2);
    hit = traceMapSegment(s, {100, 100, -100}, {2100, 100, -100});
    expect(hit.found && !hit.fraction && hit.normal == vec3{} && hit.material == 13 &&
               hit.surface == 7 && hit.entry == -1,
           "missing destination tile returns origin with boundary material");
    expect(traceMapSegment(s, {100, 100, -100}, {2100, -100, -100}).entry == 0,
           "face encountered before missing tile takes precedence");
    expect(outsideMap(s, {-32769, 0, 0}) && !outsideMap(s, {-32768, 0, 0}) &&
               outsideMap(s, {0, 0, -32768}) && !outsideMap(s, {0, 0, 32768}),
           "asymmetric signed world bounds");
}
