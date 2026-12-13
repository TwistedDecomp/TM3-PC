#pragma once
#include "game/battle/match.hpp"
#include "game/camera.hpp"

namespace tm3 {
class Renderer {
  public:
    Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    ~Renderer();
    void upload(const Scene&);
    void draw(const Scene&, const Match&, const Camera&, int width, int height);
    void checkFrame(int width, int height);

  private:
    Mesh dynamicMesh;
    int layer = -1, billboardProjection = -1;
    std::vector<size_t> starts;
    unsigned dynamicVao = 0, dynamicVbo = 0;
    unsigned program = 0, vao = 0, vbo = 0, texture = 0;
    int transform = 0, groundMatrix = 0, ground = 0, light = 0, frozen = 0;
};
} // namespace tm3
