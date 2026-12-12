#pragma once
#include "assets/disc.hpp"
#include <glm/glm.hpp>
namespace tm3 {
struct Edge {
    int neighbor, cost;
};
struct Node {
    glm::vec2 position;
    int kind, region, arrival;
    bool enabled;
    std::vector<Edge> edges;
};
struct Region {
    float bottom, top;
};
struct Navigation {
    int pursuerLimit = 1;
    std::vector<Node> nodes;
    std::vector<Region> regions;
};
Navigation loadNavigation(const Bytes&);
} // namespace tm3
