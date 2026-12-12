#include "game/ai/pursuit.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <queue>

namespace tm3 {
namespace {
glm::vec2 horizontal(vec3 v) { return {v.x, v.z}; }
} // namespace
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
        if (trace(s, a, b, Trace::Barrier).found)
            continue;
        best = i;
        score = distance;
    }
    return best;
}

// Same directed edge costs as navigation_target_search. A min heap replaces
// the intrusive sorted queue in the packed console node records.
std::vector<int> findRoute(const Navigation& nav, int from, int to) {
    const auto& nodes = nav.nodes;
    if (size_t(from) >= nodes.size() || size_t(to) >= nodes.size() || !nodes[from].enabled)
        return {};
    std::vector<int> cost(nodes.size(), std::numeric_limits<int>::max()), parent(nodes.size(), -1);
    using Entry = std::pair<int, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    cost[from] = 0;
    queue.push({0, from});
    while (!queue.empty()) {
        auto [distance, i] = queue.top();
        queue.pop();
        if (i == to) {
            std::vector<int> path;
            for (int n = to; n != -1; n = parent[n])
                path.push_back(n);
            std::reverse(path.begin(), path.end());
            return path;
        }
        if (distance != cost[i])
            continue;
        for (auto edge : nodes[i].edges) {
            int next = edge.neighbor;
            if (!nodes[next].enabled || cost[next] <= distance + edge.cost)
                continue;
            cost[next] = distance + edge.cost;
            parent[next] = i;
            queue.push({cost[next], next});
        }
    }
    return {};
}

Controls Pursuit::update(const Scene& s, Driver& car, std::span<const Driver> drivers) {
    const auto& settings = s.models[car.model].vehicle;
    Controls controls;
    auto here = horizontal(car.position);
    auto heading = horizontal(car.forward());
    const Driver* target = opponent >= 0 ? &drivers[opponent] : nullptr;
    bool direct = target && visibleContact(s, car, *target);
    float distance = target ? glm::distance(car.position, target->position) : 0;
    auto goal = here;
    if (direct) {
        search = 0;
        route.clear();
        goal = horizontal(target->position) +
               horizontal(target->velocity) * std::min(distance / 6000.f, settings.prediction / 30.f);
    } else {
        if (target && --search <= 0) {
            auto end = nearestNode(s, target->position);
            // A fresh search from the nearest node can send a driver back
            // to a waypoint it just passed. Preserve the untraveled suffix.
            if (route.empty() || route.back() != end)
                route = findRoute(s.navigation, nearestNode(s, car.position), end);
            search = 2 * settings.pathInterval;
        }
        while (!route.empty()) {
            int idx = route.front();
            auto& node = s.navigation.nodes[idx];
            float d = glm::distance(here, node.position);
            if (d > std::max(250, node.arrival)) {
                goal = node.position;
                break;
            }
            if (lastTrigger != idx) {
                if (node.kind == 5)
                    controls.jump = true;
                if (node.kind == 3)
                    for (auto link : node.edges) {
                        auto& dest = s.navigation.nodes[link.neighbor];
                        auto dir = dest.position - node.position;
                        if (dest.kind == 4 && glm::dot(dir, heading) > 0.866f * glm::length(dir))
                            turbo = 30 * 8;
                    }
                lastTrigger = idx;
            }
            route.erase(route.begin());
        }
        if (route.empty()) {
            if (!target || target->invisible)
                return controls;
            goal = horizontal(target->position);
        }
    }
    auto delta = goal - here;
    float angle =
        std::atan2(glm::dot(delta, glm::vec2(-heading.y, heading.x)), glm::dot(delta, heading));
    if (direct && target->transmission.boosting &&
        std::abs(angle) * 4096 / std::numbers::pi_v<float> <= 113)
        controls.turbo = true;
    controls.steer = std::clamp(int(std::round(angle * 22)), -16, 16);
    if (reverse > 0) {
        --reverse;
        controls.reverse = settings.reverseThrottle;
        controls.steer = angle >= 0 ? -16 : 16;
        if (!reverse) {
            search = 0;
            route.clear();
        }
        return controls;
    }
    if (std::abs(car.speed) < 100 && car.suspension.grounded)
        ++stalled;
    else
        stalled = 0;
    if (stalled > 60 || (direct && distance < 470 && car.speed >= 0)) {
        reverse = 64;
        stalled = 0;
        controls.jump = !direct;
    }
    float limit = std::min(float(settings.pathSpeed), 2300.f / (1 + 1.6f * std::abs(angle)));
    if (car.speed > limit + 150)
        controls.brake = true;
    else
        controls.throttle = car.speed < limit ? settings.throttle : 3;
    return controls;
}
} // namespace tm3
