#include "render/hud.hpp"
#include <cmath>
#include <string>

namespace tm3 {
namespace {
void sprite(Mesh& mesh, glm::vec2 at, Sprite image, vec3 tint) {
    constexpr glm::vec2 corners[] = {{0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 1}};
    for (auto corner : corners) {
        auto uv = image.uv + corner * image.size - 0.5f;
        mesh.push_back({vec3(at + corner * image.size, 0), uv, tint, image.texture});
    }
}
void number(Mesh& mesh, Sprite font, glm::vec2 at, int value, bool small, vec3 tint) {
    int columns = small ? 8 : 5;
    glm::vec2 cell = small ? glm::vec2(6) : glm::vec2(8, 12);
    auto text = std::to_string(value);
    at.x -= small ? 3 * text.size() : 7 * text.size();
    for (char c : text) {
        int glyph = c - (small ? 32 : 48);
        auto uv = font.uv + cell * glm::vec2(glyph % columns, glyph / columns);
        glm::vec2 size = small ? glm::vec2(6) : glm::vec2(7, 11);
        sprite(mesh, at, {uv, size, font.texture}, tint);
        at.x += size.x;
    }
}
} // namespace
// Position the original status panel in a 240-line viewport. The health
// strip stays full until damage simulation is ported.
void buildHud(Mesh& mesh, const Scene& s, const Driver& d) {
    mesh.clear();
    sprite(mesh, {10, 199}, s.hudPanel, vec3(1));
    auto speed = int(std::abs(d.speed) / 32);
    auto color = d.transmission.gear == 0 ? vec3(160, 80, 0) : vec3(28, 112, 128);
    number(mesh, s.hudDigits, {53, 204}, speed, false, color / 128.f);
    number(mesh, s.hudSmall, {72, 218}, 99 * d.transmission.energy / Transmission::capacity, true,
           vec3(1));
    sprite(mesh, {13, 219}, {{}, {48, 6}, ~0u}, vec3(0, 1, 0));
    const vec3 colors[] = {{1, 1, 0}, {0, 1, 0}, {.5f, .5f, 0}, {0, 1, 0}, {0, .5f, 0}, {.5f, .5f, 0}};
    for (int i = 0; i < 6; i++)
        mesh[mesh.size() - 6 + i].color = colors[i];
}
} // namespace tm3
