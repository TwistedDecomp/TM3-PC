#pragma once
#include "game/camera.hpp"
#include "game/pickups.hpp"

namespace tm3 {
class Renderer {
  public:
    Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    ~Renderer();
    void upload(const Scene&);
    void draw(const Scene&, const Driver&, const Camera&, const Pickups&, int width, int height);
    void checkFrame(int width, int height);

  private:
    Mesh hud;
    unsigned hudVao = 0, hudVbo = 0;
    unsigned program = 0, vao = 0, vbo = 0, texture = 0;
    int transform = 0, groundMatrix = 0, ground = 0, light = 0;
};
} // namespace tm3
