#include "game/ai/pursuit.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <queue>

namespace tm3 {
namespace {
glm::vec2 horizontal(vec3 v) { return {v.x, v.z}; }
int nearest(const Scene& s, vec3 position) {
    int region = 0;
    for (size_t i = 0; i < s.navigation.regions.size(); ++i) {
        auto band = s.navigation.regions[i];
        if (position.y > band.bottom && position.y <= band.top)
            region = i;
    }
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
} // namespace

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

void Pursuit::chooseAction(const DriveSettings& spec, Driver& car, float angle, float distance,
                           Controls& controls) {
    int bearing = std::abs(angle) * 4096 / std::numbers::pi_v<float>;
    auto& limits = spec.targetAngles;
    auto& ranges = spec.targetDistances;
    int band = distance < ranges[0] ? 0 : distance < ranges[1] ? 1 : distance < ranges[2] ? 2 : -1;
    int sector = bearing < limits[0]   ? 0
                 : bearing < limits[1] ? 3
                 : bearing > limits[2] ? 6
                 : bearing > limits[3] ? 9
                                       : -1;
    if (band < 0 || sector < 0)
        return;
    controls.primary = sector == 0 && band < 2;
    if (actionDelay > 0 || car.inventory.cooldown > 0)
        return;
    actionDelay = 2 * (spec.actionInterval + 1);
    if (!random)
        random = unsigned(car.model);
    random = random * 1103515245u + 12345u;
    int roll = (random >> 16) % 100;
    int cumulative = 0;
    auto& odds = spec.actions[sector + band];
    for (int slot = SlotCount - 1; slot >= 0; --slot) {
        cumulative += odds[slot];
        if (cumulative >= roll) {
            car.inventory.selected = slot;
            controls.secondary = true;
            controls.lookBack = sector >= 6;
            break;
        }
    }
}

Controls Pursuit::update(const Scene& s, Driver& car, const Driver& target) {
    const auto& settings = s.models[car.model].vehicle;
    Controls controls;
    auto here = horizontal(car.position);
    auto heading = horizontal(car.forward());
    vec3 lift{0, 80, 0};
    float distance = glm::distance(car.position, target.position);
    bool direct =
        distance < settings.targetRadius && !trace(s, car.position + lift, target.position + lift).found;
    auto goal = horizontal(target.position);
    if (actionDelay > 0)
        --actionDelay;
    if (direct) {
        auto diff = goal - here;
        float bearing =
            std::atan2(glm::dot(diff, glm::vec2(-heading.y, heading.x)), glm::dot(diff, heading));
        chooseAction(settings, car, bearing, distance, controls);
        search = 0;
        route.clear();
        goal += horizontal(target.velocity) * std::min(distance / 6000.f, settings.prediction / 30.f);
    } else {
        if (--search <= 0) {
            auto end = nearest(s, target.position);
            // A fresh search from the nearest node can send a driver back
            // to a waypoint it just passed. Preserve the untraveled suffix.
            if (route.empty() || route.back() != end)
                route = findRoute(s.navigation, nearest(s, car.position), end);
            search = 90;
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
                            turbo = 60;
                    }
                lastTrigger = idx;
            }
            route.erase(route.begin());
        }
    }
    auto delta = goal - here;
    float angle =
        std::atan2(glm::dot(delta, glm::vec2(-heading.y, heading.x)), glm::dot(delta, heading));
    controls.steer = std::clamp(int(std::round(angle * 22)), -16, 16);
    if (turbo > 0) {
        --turbo;
        controls.turbo = true;
    }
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
