#include "assets/navigation.hpp"
#include "assets/reader.hpp"
namespace tm3 {
Navigation loadNavigation(const Bytes& bytes) {
    File f{bytes};
    size_t base = f.u32(12), end = f.u32(16);
    Navigation nav;
    size_t settings = f.u32(8);
    if (settings != f.u32(12))
        nav.pursuerLimit = f.u8(settings + 286);
    if (base == end)
        return nav;
    require(base + 28 <= end && end <= bytes.size() && f.u32(base) == 0x44204941 &&
                f.u32(base + 4) == 0x00415441,
            "Invalid navigation header");
    // loadNavigationMap lays out packed region headers, points and slots,
    // then nodes and their contiguous, variable-length edge lists.
    size_t regions = f.u16(base + 8), nodes = f.u16(base + 10), edges = f.u16(base + 12);
    size_t cursor = base + 28 + regions * 40;
    for (size_t i = 0; i < regions; ++i) {
        auto p = base + 28 + i * 40;
        auto& region =
            nav.regions.emplace_back(Region{-float(f.i16(p + 16)), -float(f.i16(p + 18)), {}});
        size_t points = f.u16(p + 22), slots = f.u16(p + 24);
        auto point = [&](size_t index) {
            require(index < points, "Invalid navigation slot endpoint");
            auto offset = cursor + index * 4;
            return glm::ivec2(f.i16(offset), -f.i16(offset + 2));
        };
        size_t start = cursor + points * 4;
        require(start + slots * 8 <= end, "Invalid navigation slot table");
        for (size_t j = 0; j < slots; ++j) {
            auto slot = start + j * 8;
            region.slots.push_back({point(f.u16(slot + 4)), point(f.u16(slot + 6)), f.u8(slot) != 0});
        }
        cursor = start + slots * 8;
    }
    size_t link = cursor + nodes * 28, limit = link + edges * 4;
    require(limit <= end, "Invalid navigation sections");
    for (size_t i = 0; i < nodes; ++i, cursor += 28) {
        int count = f.u8(cursor + 8), region = f.u8(cursor + 10);
        require(size_t(region) < regions && link + 4 * count <= limit, "Invalid navigation node");
        Node n{{f.i16(cursor), -f.i16(cursor + 2)},
               f.u8(cursor + 9),
               region,
               f.u16(cursor + 12),
               f.u8(cursor + 11) != 0,
               {}};
        for (int j = 0; j < count; ++j, link += 4) {
            auto neighbor = f.u16(link + 2);
            require(neighbor < nodes, "Invalid navigation edge");
            n.edges.push_back({neighbor, f.u16(link)});
        }
        nav.nodes.push_back(std::move(n));
    }
    require(link == limit, "Incorrect navigation edge count");
    return nav;
}
} // namespace tm3
