#include "render/hud.hpp"
#include <algorithm>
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
void label(Mesh& mesh, Sprite font, glm::vec2 at, std::string_view text) {
    at.x -= 3 * text.size();
    for (char c : text) {
        int i = c - 32;
        auto uv = font.uv + glm::vec2(i % 8, i / 8) * 6.f;
        sprite(mesh, at, {uv, {6, 6}, font.texture}, vec3(1));
        at.x += 6;
    }
}

void bar(Mesh& mesh, glm::vec2 at, glm::vec2 size, vec3 color) {
    sprite(mesh, at, {{}, size, ~0u}, color);
}

void icon(Mesh& mesh, const Scene& scene, int index, glm::vec2 center, float angle) {
    // Orthographic HUD projection of the same Gouraud model used in the arena.
    auto range = scene.pickupRanges[index];
    float radius = 1;
    for (size_t i = range.first; i < range.first + range.count; ++i)
        radius = std::max(radius, glm::length(scene.pickupModels[i].position));
    for (size_t i = range.first; i < range.first + range.count; ++i) {
        Vertex v = scene.pickupModels[i];
        auto p = v.position;
        auto x = p.x * std::cos(angle) + p.z * std::sin(angle);
        v.position = vec3(center + glm::vec2(x, -p.y) * (14.f / radius), 0);
        mesh.push_back(v);
    }
}
} // namespace

void buildHud(Mesh& mesh, const Scene& s, const Match& match, glm::vec2 viewport) {
    const auto& d = match.drivers.front();
    mesh.clear();
    const float w = viewport.x, h = viewport.y;
    sprite(mesh, {10, h - 41}, s.hudPanel, vec3(1));
    auto speed = int(std::abs(d.speed) / 32);
    auto color = d.transmission.gear == 0 ? vec3(160, 80, 0) : vec3(28, 112, 128);
    number(mesh, s.hudDigits, {53, h - 36}, speed, false, color / 128.f);
    number(mesh, s.hudSmall, {72, h - 22}, 99 * d.transmission.energy / Transmission::capacity, true,
           vec3(1));
    for (int i = 0; i < d.vitals.reserves; ++i)
        bar(mesh, {14.f + i * 6, h - 30}, {5, 5}, vec3(.75f, .75f, 0));
    bar(mesh, {13, h - 21}, {48 * d.vitals.health / d.vitals.maximum, 6}, vec3(0, 1, 0));
    const vec3 colors[] = {{1, 1, 0}, {0, 1, 0}, {.5f, .5f, 0}, {0, 1, 0}, {0, .5f, 0}, {.5f, .5f, 0}};
    for (int i = 0; i < 6; i++)
        mesh[mesh.size() - 6 + i].color = colors[i];
    sprite(mesh, {w - 70, h - 56}, s.hudRight, vec3(1));
    float energy = 25 * d.specialEnergy / Driver::energyLimit;
    bar(mesh, {w - 17, h - 28 - energy}, {4, energy}, vec3(.68f, .68f, 1));
    int slot = d.inventory.selected;
    int ammo = d.inventory.ammo[slot];
    if (ammo) {
        number(mesh, s.hudSmall, {w - 61, h - 35}, ammo, true, vec3(1));
        icon(mesh, s, definitions[slot].model, {w - 35, h - 39}, d.iconAngle);
    }
    label(mesh, s.hudSmall, {w - 39, h - 22},
          match.combat.active(0, slot) ? "DETONATE"
          : ammo                       ? definitions[slot].name
                                       : "EMPTY");
    if (match.drivers.size() > 1) {
        sprite(mesh, {10, 12}, s.hudRadar, vec3(1));
        if (match.target >= 0) {
            auto& t = match.drivers[match.target];
            bar(mesh, {14, 15}, {77 * t.vitals.health / t.vitals.maximum, 7}, vec3(0, .55f, 0));
            label(mesh, s.hudSmall, {54, 16}, s.models[t.model].name);
        } else
            label(mesh, s.hudSmall, {54, 16}, "NO TARGET");
        number(mesh, s.hudSmall, {66, 39}, match.opponents(), true, vec3(1));
        auto forward = d.forward();
        auto right = glm::cross(forward, vec3(0, 1, 0));
        bar(mesh, {33, 48}, {2, 2}, vec3(1));
        for (auto& t : match.drivers) {
            if (!t.model || !t.vitals.alive())
                continue;
            auto delta = t.position - d.position;
            glm::vec2 radar{glm::dot(right, delta), -glm::dot(forward, delta)};
            radar /= std::max(512.f, glm::length(radar) / 22);
            bar(mesh, glm::vec2(33, 48) + radar, {2, 2}, s.models[t.model].radarColor);
        }
    }
    const auto& messages = match.messages.lines();
    float panelWidth = 0;
    for (auto line : messages)
        if (line.size() * 6 + 108 < w - 16)
            panelWidth = std::max(panelWidth, float(line.size() * 6 + 4));
    if (panelWidth) {
        glm::vec2 size{panelWidth, messages.size() * 8.f + 2};
        bar(mesh, {101, 13}, size + 2.f, vec3(.8f));
        bar(mesh, {102, 14}, size, vec3(.04f));
        float y = 16;
        for (auto line : messages) {
            if (line.size() * 6 + 108 >= w - 16)
                continue;
            label(mesh, s.hudSmall, {104 + 3.f * line.size(), y}, line);
            y += 8;
        }
    }
    if (match.outcome != Outcome::Playing) {
        bar(mesh, viewport * .5f - glm::vec2(75, 16), {150, 32}, vec3(.04f));
        label(mesh, s.hudSmall, viewport * .5f - glm::vec2(0, 10),
              match.outcome == Outcome::Victory ? "VICTORY" : "DEFEAT");
        label(mesh, s.hudSmall, viewport * .5f + glm::vec2(0, 4), "R OR START TO RESTART");
    } else if (!d.vitals.alive()) {
        auto at = glm::vec2(w * .5f, h - 24);
        bar(mesh, at - glm::vec2(48, 4), {96, 14}, vec3(.04f));
        label(mesh, s.hudSmall, at, "RESPAWN IN " + std::to_string((d.vitals.respawn + 59) / 60));
    }
}
} // namespace tm3
