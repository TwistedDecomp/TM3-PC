#pragma once
#include "game/drive.hpp"

namespace tm3 {
class Renderer {
  public:
    Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    ~Renderer();
    void upload(const Scene&);
    void draw(const Scene&, const Driver&, int width, int height);
    void checkFrame(int width, int height);

  private:
    unsigned program = 0, vao = 0, vbo = 0, texture = 0;
    int transform = 0, groundMatrix = 0, ground = 0, light = 0;
};
} // namespace tm3
