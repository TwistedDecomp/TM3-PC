#include "game/battle/arcs.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/contact.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace tm3 {
namespace {
vec3 pivot(const Scene& s, const Driver& driver) {
    return driver.position + driver.up * (s.models[driver.model].extent.y * .5f);
}
void path(Combat& combat, const ArcNode& node, Ribbon& link, const Scene& scene,
          std::span<Driver> cars) {
    if (link.target >= 0)
        link.end = pivot(scene, cars[link.target]);
    else {
        float angle = (link.age % 32) * (2 * std::numbers::pi_v<float> / 32);
        link.end =
            node.position + node.basis * vec3(1024 * std::cos(angle), -64, -1024 * std::sin(angle));
    }
    // updateRibbonPath and updateTexturedRibbon each advance the counter.
    link.age += 2;
    link.points[0] = node.position;
    link.count = 1;
    auto delta = link.end - node.position;
    int length = int(glm::length(delta));
    if (!length)
        return;
    auto direction = glm::normalize(delta);
    auto side = glm::cross(vec3(0, 1, 0), direction);
    side = glm::length(side) > .001f ? glm::normalize(side) : vec3(1, 0, 0);
    auto other = glm::cross(side, direction);
    link.edge = side * 32.f;
    int range = std::max(40, length / 2);
    int minStep = std::max(40, length / 16);
    int distance = 0;
    while (link.count < int(link.points.size()) && distance < length) {
        distance += std::max(minStep, combat.randomEffect() % range);
        auto& point = link.points[link.count++];
        if (distance >= length)
            point = link.end;
        else {
            int x = combat.randomEffect() % (range / 8);
            int z = combat.randomEffect() % (range / 8);
            point = node.position + direction * float(distance) + side * float(x) + other * float(z);
        }
    }
}
} // namespace

void startArc(Combat& combat, const Scene& scene, const Driver& d, int slot) {
    if (slot == Special) {
        auto& node = combat.arcs.emplace_back(ArcNode{int(d.model), pivot(scene, d), 2048, 1536, 10});
        auto right = glm::normalize(glm::cross(d.forward(), d.up));
        node.basis = {right, d.up, glm::cross(right, d.up)};
        node.voice = combat.nextVoice++;
        combat.sounds.push_back({carSoundBase + int(d.model), 0x616, node.position, node.voice});
        return;
    }
    bool ship = slot == Ship;
    for (auto& point : scene.targets) {
        if (point.kind != (ship ? 5 : 3))
            continue;
        combat.arcs.push_back(
            {-1, point.position, ship ? 6144 : 8192, ship ? 512 : 1536, ship ? 20 : 10});
        combat.sounds.push_back({26, 4096, point.position});
    }
}

void advanceArcs(Combat& combat, const Scene& s, std::span<Driver> cars) {
    std::erase_if(combat.arcs, [&](ArcNode& node) {
        bool expired = ++node.age > 180;
        if (node.owner >= 0) {
            auto& owner = cars[node.owner];
            node.position = pivot(s, owner);
            expired |= !owner.vitals.alive();
            if (expired || !(node.age & 1))
                combat.sounds.push_back(
                    {carSoundBase + node.owner, expired ? 0 : 0x616, node.position, node.voice});
        }
        if (expired)
            return true;
        if (node.age & 1)
            return false;
        if (node.owner < 0)
            combat.arcFlash = (combat.randomEffect() & 3) == 3;
        // The node tests range, independent of the projectile line of sight.
        for (size_t i = 0; i < cars.size(); ++i) {
            auto& car = cars[i];
            if (int(i) == node.owner)
                continue;
            auto pos = pivot(s, car);
            bool inRange = car.vitals.alive() && distance3D(pos - node.position) < node.range;
            auto link = std::find_if(node.links.begin(), node.links.end(),
                                     [&](auto& r) { return r.target == int(i); });
            if (link != node.links.end()) {
                if (!inRange) {
                    if (node.links.size() > 1)
                        node.links.erase(link);
                    else
                        link->target = -1;
                }
            } else if (inRange && (node.owner >= 0 || pos.y < node.position.y)) {
                if (node.links.front().target < 0)
                    node.links.front().target = int(i);
                else if (node.links.size() < 16)
                    node.links.emplace_back().target = int(i);
                else
                    return true;
                contactImpulse(s.models[car.model], car, vec3(0, node.lift, 0));
            }
        }
        for (auto& link : node.links) {
            path(combat, node, link, s, cars);
            // The ribbon's collision sphere is at its endpoint.
            for (auto& car : cars)
                if (car.vitals.alive() && car.touches(s, link.end, 128))
                    car.vitals.damage(node.damage);
        }
        return false;
    });
    if (combat.arcFlash &&
        std::none_of(combat.arcs.begin(), combat.arcs.end(), [](auto& node) { return node.owner < 0; }))
        combat.arcFlash = false;
}
} // namespace tm3
