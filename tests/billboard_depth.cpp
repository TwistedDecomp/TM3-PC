#include "render/renderer.hpp"
#include "test.hpp"
#include <epoxy/gl.h>

using namespace tm3;

// Read the middle of a blue wall at depth 1000. A red burst is visible
// through its first 96 ordering buckets, but cannot cross a larger gap.
void testBillboardDepth(Renderer& renderer) {
    Scene scene;
    scene.models[0].extent = {60, 120, 100};
    scene.models[0].vram = scene.vram;
    scene.spawns.push_back({{}, {0, 0, -1}});
    scene.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    for (int k : {0, 1, 2, 2, 1, 3})
        scene.terrain.push_back({{k & 1 ? 800 : -800, k & 2 ? 800 : -800, -1000}, {}, {0, 0, 1}, ~0u});
    scene.fixedVertices = scene.terrain.size();
    scene.vram[0] = 0x801f;
    scene.effects[0].push_back({{}, 2 << 7}); // Direct color page, texel (0, 0).
    renderer.upload(scene);
    Match match(scene);
    Camera camera;
    camera.view = View::InCar;
    auto red = [&] {
        renderer.draw(scene, match, camera, 320, 240);
        uint8_t pixel[4];
        glReadPixels(160, 120, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        expect(glGetError() == GL_NO_ERROR && pixel[2] > 240, "blue wall under additive sprite");
        return pixel[0];
    };
    auto& combat = match.combat;
    auto visible = [&](int depth) {
        combat.particles.clear();
        combat.spawnParticle(scene, {0, 0, -depth}, 256, 0, {});
        combat.beginFrame();
        combat.beginFrame();
        return red() > 240;
    };
    expect(!visible(35) && visible(36), "first billboard bucket is nine");
    expect(visible(1380) && !visible(1388), "billboard bias is 96 buckets of four units");
    combat.particles.clear();
    scene.effectSprites[2] = scene.effects[0];
    auto& wave = combat.streams.emplace_back(StreamSegment{Effect::Wave, 0});
    wave.age = 1;
    auto waveVisible = [&](int depth) {
        wave.center.z = depth;
        return red() > 90;
    };
    expect(!waveVisible(35) && waveVisible(36), "first wave bucket is nine");
    expect(waveVisible(1252) && !waveVisible(1260), "wave bias is 64 buckets of four units");
    wave.age = 16;
    expect(!waveVisible(800), "last wave movement has zero tint");
}
