#include "game/ai/pursuit.hpp"
#include <algorithm>
#include <limits>
#include <queue>
#include <tuple>

namespace tm3 {
namespace {
bool available(const Navigation& nav, std::span<const Driver> cars, std::span<const Pursuit> actors,
               int index) {
    int count = 0;
    for (size_t i = 1; i < actors.size(); ++i)
        if (actors[i].opponent == index && cars[i].vitals.alive())
            ++count;
    return count < (index == 0 ? nav.pursuerLimit : 1);
}
} // namespace

void Pursuit::setOpponent(int index) {
    // setActorOwner clears the running totals even on a switch to roaming.
    playerDamage = 0;
    opponent = index;
}

void Pursuit::reactToDamage(const Scene& s, Driver& car, std::span<const Driver> cars,
                            std::span<const Pursuit> actors) {
    // considerDamageSourceAsTarget permits roaming (including timed
    // detours) and pursuit of another CPU. Player tracking is excluded.
    for (int amount : car.playerHits) {
        if (!car.vitals.alive() || !cars.front().vitals.alive() || opponent == 0)
            break;
        playerDamage += amount;
        if (playerDamage <= s.models[car.model].vehicle.damageTargetThreshold ||
            !available(s.navigation, cars, actors, 0))
            continue;
        // A failed search spends the accumulated damage but preserves
        // the current owner. A full pursuer roster keeps the total.
        playerDamage = 0;
        auto path =
            findRoute(s.navigation, nearestNode(s, car.position), nearestNode(s, cars.front().position));
        if (path.empty())
            continue;
        setOpponent(0);
        timedRoam = false;
        beginRoute(s, car, std::move(path));
        search = 0;
        break;
    }
    car.playerHits.clear();
}

// navigation_roaming_search.c uses fresh random costs on enabled links.
// Stop at the requested depth or use the final reachable node.
std::vector<int> Pursuit::roam(const Navigation& nav, int start, int length) {
    auto& nodes = nav.nodes;
    if (size_t(start) >= nodes.size() || !nodes[start].enabled)
        return {};
    std::vector<int> parent(nodes.size(), -1), depth(nodes.size(), 1), cost(nodes.size(), 65536);
    using Entry = std::tuple<int, int, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    int order = 0, last = start;
    cost[start] = 0;
    queue.emplace(0, order, start);
    while (!queue.empty()) {
        auto [value, stamp, node] = queue.top();
        queue.pop();
        if (cost[node] != value)
            continue;
        last = node;
        if (depth[node] >= length)
            break;
        auto& edges = nodes[node].edges;
        for (auto it = edges.rbegin(); it != edges.rend(); ++it) {
            int next = it->neighbor;
            if (!nodes[next].enabled)
                continue;
            int candidate = value + roll() % 4096;
            if (candidate >= cost[next])
                continue;
            parent[next] = node;
            depth[next] = depth[node] + 1;
            cost[next] = candidate;
            queue.emplace(candidate, --order, next);
        }
    }
    std::vector<int> path;
    for (int n = last; n >= 0; n = parent[n])
        path.push_back(n);
    std::reverse(path.begin(), path.end());
    return path;
}

Command Pursuit::drive(const Scene& s, Driver& car, std::span<const Driver> drivers,
                       std::span<const Pursuit> actors, const Combat& combat, Controls& input) {
    if (opponent >= 0 && !drivers[opponent].vitals.alive()) {
        setOpponent(-1);
        route.clear();
        search = 0;
    }
    // updateActorState evaluates firing before the steering state can
    // switch pursuit. prepareWeaponAimTarget uses the lock at launch.
    Controls actions;
    auto command = combatInput(s, car, drivers, combat, actions);
    if (decisionFrame(car, combat))
        plan(s, car, drivers, actors);
    input = update(s, car, drivers);
    input.primary = actions.primary;
    input.secondary = actions.secondary;
    input.lookBack = actions.lookBack;
    input.turbo |= actions.turbo;
    input.target = opponent;
    return command;
}

void Pursuit::plan(const Scene& scene, const Driver& car, std::span<const Driver> cars,
                   std::span<const Pursuit> actors) {
    auto& nav = scene.navigation;
    auto& spec = scene.models[car.model].vehicle;
    if (opponent >= 0) {
        // Only pursueActorOwner runs the detour timer. Following a path
        // toward an unseen vehicle does not count down the interval.
        if (!visibleContact(scene, car, cars[opponent]) || --pathDelay >= 0)
            return;
        pathDelay = spec.pathInterval + (roll() % 300) / 4;
        auto detour = roam(nav, nearestNode(scene, car.position), roll() % 4 + 2);
        if (!detour.empty()) {
            setOpponent(-1);
            timedRoam = true;
            beginRoute(scene, car, std::move(detour));
            search = 0;
        }
        return;
    }

    if (route.empty()) {
        timedRoam = false;
        // chooseEligibleActorOwner only considers player slots here.
        if (cars.front().vitals.alive() && available(nav, cars, actors, 0)) {
            setOpponent(0);
            search = 0;
            return;
        }
        beginRoute(scene, car, roam(nav, nearestNode(scene, car.position), 15));
        if (!route.empty())
            setOpponent(-1);
    }
    if (timedRoam)
        return;
    // A normal roaming route can be interrupted by a visible contact.
    // actor_steering_state.c skips nearby cars and takes the nearest
    // eligible target, with roster order breaking ties.
    float best = std::numeric_limits<float>::max();
    for (size_t i = 0; i < cars.size(); ++i) {
        if (!available(nav, cars, actors, int(i)) || !visibleContact(scene, car, cars[i]))
            continue;
        auto delta = cars[i].position - car.position;
        float distance = glm::length(glm::vec2(delta.x, delta.z));
        if (distance > spec.nearDistance && distance < best) {
            setOpponent(int(i));
            best = distance;
        }
    }
    if (opponent >= 0) {
        route.clear();
        search = 0;
    }
}
} // namespace tm3
