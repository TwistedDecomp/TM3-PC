#include "game/ai/pursuit.hpp"
#include "game/battle/fixed.hpp"
#include <algorithm>

namespace tm3 {
int regionAt(const Navigation& nav, float height) {
    for (size_t i = 0; i < nav.regions.size(); ++i)
        if (height > nav.regions[i].bottom && height <= nav.regions[i].top)
            return int(i);
    return 0;
}

namespace {
// navigation_slot_intersection.c checks a single winding. Flip the
// determinant because the map loader reverses the Z coordinate.
int determinant(glm::ivec2 a, glm::ivec2 b) {
    return int16_t(a.y) * int16_t(b.x) - int16_t(a.x) * int16_t(b.y);
}
glm::vec2 horizontal(vec3 v) { return {v.x, v.z}; }
} // namespace
bool navigationBlocked(const Region& region, glm::vec2 from, glm::vec2 to) {
    glm::ivec2 start(glm::round(from)), end(glm::round(to));
    auto delta = end - start;
    auto low = glm::min(start, end), high = glm::max(start, end);
    // Any intersection suffices for visibility and routing. The console
    // uses a cell hierarchy to find a particular slot for steering probes.
    for (const auto& slot : region.slots) {
        if (!slot.enabled || glm::any(glm::lessThan(high, glm::min(slot.first, slot.last))) ||
            glm::any(glm::greaterThan(low, glm::max(slot.first, slot.last))))
            continue;
        auto edge = slot.last - slot.first;
        auto offset = start - slot.first;
        int det = determinant(delta, edge);
        if (det <= 0)
            continue;
        int t = determinant(edge, offset), u = determinant(delta, offset);
        if (t >= 0 && t <= det && u >= 0 && u <= det)
            return true;
    }
    return false;
}

void Pursuit::beginRoute(const Scene& scene, const Driver& car, std::vector<int> path) {
    route = std::move(path);
    const auto& nav = scene.navigation;
    if (route.size() < 2 || nav.regions.empty())
        return;
    // beginActorPath probes the second node, clipping long probes to
    // twice the normalized Q12 direction.
    auto from = glm::round(horizontal(car.position));
    glm::ivec2 delta(nav.nodes[route[1]].position - from);
    int distance = vectorLength({delta.x, 0, delta.y});
    if (distance > 8192)
        delta = (delta * 4096 / distance) * 2;
    const auto& region = nav.regions[regionAt(nav, car.position.y)];
    if (!navigationBlocked(region, from, from + glm::vec2(delta)))
        route.erase(route.begin());
}

int nearestNode(const Scene& s, vec3 position) {
    int region = regionAt(s.navigation, position.y);
    int best = -1;
    float score = 8192;
    for (size_t i = 0; i < s.navigation.nodes.size(); ++i) {
        auto& node = s.navigation.nodes[i];
        if (!node.enabled || node.region != region)
            continue;
        float distance = glm::distance(horizontal(position), node.position);
        if (distance >= score)
            continue;
        auto a = position + vec3(0, 80, 0);
        auto b = vec3(node.position.x, a.y, node.position.y);
        if (s.navigation.regions.empty()
                ? trace(s, a, b, Trace::Barrier).found
                : navigationBlocked(s.navigation.regions[region], horizontal(a), node.position))
            continue;
        best = i;
        score = distance;
    }
    return best;
}

} // namespace tm3
