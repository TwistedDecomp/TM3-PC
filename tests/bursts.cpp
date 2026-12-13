#include "assets/mesh.hpp"
#include "render/effects.hpp"
#include "test.hpp"

using namespace tm3;
void testBursts() {
    // Independent UVs, including a flipped U axis and a non-square frame.
    Bytes raw{93, 80, 0x34, 0x12, 31, 80, 0x56, 0, 93, 48, 31, 48};
    auto texture = quadTexture(File{raw}, 0);
    expect(texture.texture == 0x12340056 && texture.uv[1] == glm::vec2(31, 80) &&
               texture.uv[2] == glm::vec2(93, 48),
           "decode the palette, page and independent texture corners");
    Scene s;
    s.models.clear();
    s.effects[0] = {texture, {{}, 25}};
    Match m(s);
    Mesh mesh;
    auto& c = m.combat;
    c.spawnParticle(s, {0, 0, -1000}, 101, 0, {0, 700, 0});
    for (int step = 0; step <= 10; ++step) {
        auto ranges = buildEffects(mesh, s, m, Camera{});
        expect(!ranges.billboardStart, "burst only uses the billboard range");
        if (step < 2 || step == 10) {
            expect(mesh.empty() && c.particles.empty() == (step == 10),
                   "registration and removal bracket four visible ticks");
        } else {
            auto center = vec3(0, 11.5f * step, -1000);
            expect(mesh.size() == 6 && mesh[0].position == center + vec3(-50, 50, 0) &&
                       mesh[4].position == center + vec3(50, -50, 0) &&
                       mesh[0].color == vec3(255 / 128.f),
                   "odd burst extent, upward motion and bright modulation");
            expect(mesh[0].texture == (step < 6 ? texture.texture : 25),
                   "two full ticks per frame including the first");
            if (step == 2)
                expect(mesh[0].uv == texture.uv[0] && mesh[1].uv == texture.uv[1] &&
                           mesh[2].uv == texture.uv[2] && mesh[4].uv == texture.uv[3],
                       "billboard preserves both flipped axes");
        }
        c.beginFrame();
    }
    s.effects[5] = {texture};
    c.spawnParticle(s, {32766, 12, -1000}, 65, 5, {256, 0, 0}, 30);
    c.beginFrame();
    c.beginFrame();
    buildEffects(mesh, s, m, Camera{});
    expect(mesh.at(0).color == vec3(.5f) && c.particles.front().position == vec3(-32761, 44, -1000),
           "spark uses half modulation, bottom anchor and signed 16-bit travel");
    c.beginFrame();
    c.beginFrame();
    expect(c.particles.empty(), "one tick per spark frame");
}
