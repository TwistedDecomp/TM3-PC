#include "app/window.hpp"
#include "audio/effects.hpp"
#include "game/battle/flight.hpp"
#include "pilot.hpp"
#include "render/renderer.hpp"
#include "test.hpp"
#include <cstdlib>
#include <iostream>
#include <optional>

using namespace tm3;
void testBillboardDepth(Renderer&);
namespace {
// Exercise the actual center mount and suspension in each CAR file. The
// Hollywood spawn imparts motion on the launch frame, unlike the static
// unit fixture. Measure rise from the mount before recoil moves the body.
void rainLaunch(Disc& disc, size_t car, Renderer* renderer) {
    auto scene = loadScene(disc, 0, car, false);
    if (renderer)
        renderer->upload(scene);
    Match match(scene);
    auto& driver = match.drivers.front();
    driver.inventory.selected = Rain;
    driver.inventory.ammo[Rain] = 2;
    auto& shots = match.combat.shots;
    Camera camera;
    float origin = 0;
    std::cout << scene.models.front().name << " solo Rain" << std::flush;
    for (int frame = 0; frame <= 72; ++frame) {
        match.step(scene, {.secondary = frame == 0 || frame == 20});
        if (!frame)
            origin = mountPosition(scene.models.front(), driver, Mount::Center).y;
        if (frame == 1 || frame == 19)
            expect(shots.size() == 1 && shots.front().target == -1 &&
                       shots.front().position.y - origin == (frame == 1 ? 73 : 390) &&
                       driver.inventory.ammo[Rain] == 2,
                   "Rain failed to climb from the center mount");
        if (frame == 20)
            expect(shots.size() == 6 && driver.inventory.ammo[Rain] == 1,
                   "Rain second press must split one round");
        if (renderer) {
            camera.update(scene, driver, false);
            if (frame == 1 || frame == 19 || frame == 23 || frame == 51 || frame == 72) {
                renderer->draw(scene, match, camera, 960, 540);
                renderer->checkFrame(960, 540);
            }
        }
    }
    expect(shots.empty() && match.combat.fires.size() == 6, "Rain failed to land all six fires");
    // Park on an actual drop after the bursts clear. Holding contact must
    // not cancel periodic damage, even with overlapping patches.
    while (match.combat.tick < 120)
        match.step(scene, {});
    driver.position = match.combat.fires.front().position;
    driver.position.y = groundHeight(scene, driver.position + vec3(0, 500, 0));
    driver.velocity = {};
    auto health = driver.vitals.health;
    auto checkFrame = [&] {
        if (!renderer)
            return;
        camera.reset();
        camera.update(scene, driver, false);
        renderer->draw(scene, match, camera, 960, 540);
        renderer->checkFrame(960, 540);
    };
    for (int i = 0; i < 60; ++i)
        match.step(scene, {});
    expect(driver.burnTicks == 120 && driver.vitals.health == health - 150,
           "one second on a Rain patch must cost 150 health");
    checkFrame();
    match.step(scene, {.turbo = true});
    expect(!driver.burnTicks && !driver.burnVoice, "turbo failed to extinguish Rain");
    checkFrame();
    for (int i = 0; i < 3; ++i)
        match.step(scene, {.turbo = true});
    expect(
        std::any_of(match.combat.particles.begin(), match.combat.particles.end(),
                    [](const Particle& p) { return p.visible() && p.sequence == 2 && p.size == 100; }),
        "turbo failed to emit smoke after escaping Rain");
    checkFrame();
    if (!car) {
        // Start far enough from the island to put all four wheels in water.
        auto water = std::find_if(scene.collision.begin(), scene.collision.end(), [&](auto& face) {
            return face.surface == 3 && face.normal.y > .75f &&
                   !scene.wheelSprites.at(face.material).frames.empty();
        });
        expect(water != scene.collision.end(), "Hollywood water material");
        auto& v = water->vertices;
        driver.reset(scene, 0);
        driver.position = v[0] + (v[1] - v[0]) * .3f + (v[3] - v[0]) * .55f;
        driver.yaw = 0;
        driver.velocity.z = -2500;
        driver.speed = 2500;
        match.combat.ignite(driver);
        match.step(scene, {});
        match.step(scene, {});
        expect(!driver.burnTicks && !driver.burnVoice && driver.vitals.health == driver.vitals.maximum,
               "Hollywood water failed to extinguish a moving car");
        expect(match.combat.sprays.size() == 4 &&
                   std::count_if(match.combat.sounds.begin(), match.combat.sounds.end(),
                                 [](const SoundEvent& e) { return e.sample == 28; }) == 4,
               "Hollywood water must produce four wheel sprites and sounds");
        match.step(scene, {});
        match.step(scene, {});
        expect(match.combat.sprays.front().visible, "first water sprite update");
        checkFrame();
    }
    std::cout << " landed six fires, burned and extinguished\n";
}

// Drive the actual match loop so a trigger cannot advance its new emitter
// during the same vehicle update. Let the opponent move and return fire.
void streamAttack(Disc& disc, size_t car, Renderer* renderer) {
    auto scene = loadScene(disc, 0, car, true);
    scene.models.resize(2);
    if (renderer)
        renderer->upload(scene);
    Match match(scene);
    auto& owner = match.drivers.front();
    auto& target = match.drivers.back();
    owner.inventory.selected = Special;
    target.position = owner.position + owner.forward() * 806.f;
    target.position.y = groundHeight(scene, target.position + vec3(0, 350, 0));
    target.yaw = owner.yaw + glm::radians(180.f);
    const auto& name = scene.models.front().name;
    bool wave = name == "THUMPER";
    int count = 0;
    Camera camera;
    for (int frame = 0; frame <= 98; ++frame) {
        match.step(scene, {.secondary = frame == 0});
        const auto& parts = match.combat.streams;
        if (!(frame & 1)) {
            for (auto& part : parts)
                if (!part.owner && !part.age)
                    ++count;
        }
        if (frame < 2)
            expect(!count, "same-tick stream emission");
        if (frame == 2)
            expect(count == 1 && !parts.front().registered(scene), "first segment starts unregistered");
        if (frame == 4)
            expect(count == 2 && parts.front().registered(scene), "first segment enters the grid");
        if (frame == 24)
            expect(target.vitals.health < target.vitals.maximum && bool(target.burnTicks) == !wave &&
                       bool(target.frozen) == (name == "DARKSIDE"),
                   "moving target missed stream damage or status");
        if (renderer && (frame == 4 || frame == 12 || frame == 24 || frame == 48 || frame == 72)) {
            camera.update(scene, owner, false);
            renderer->draw(scene, match, camera, 960, 540);
            renderer->checkFrame(960, 540);
        }
    }
    expect(count == (wave ? 15 : 32) && match.combat.streams.empty() && match.combat.emitters.empty(),
           "stream count or cleanup");
}

// Give the CPU the special and let its own action table select it. No
// inputs after placement. The close start exercises pursuit after respawn.
void computerStream(Disc& disc, size_t car, Renderer* renderer) {
    auto scene = loadScene(disc, 0, car, true);
    scene.models.resize(2);
    std::swap(scene.models[0], scene.models[1]);
    if (renderer)
        renderer->upload(scene);
    Match match(scene);
    auto& player = match.drivers.front();
    auto& enemy = match.drivers.back();
    enemy.position = player.position + player.forward() * 425.f;
    enemy.position.y = groundHeight(scene, enemy.position + vec3(0, 300, 0));
    enemy.yaw = player.yaw + glm::radians(180.f);
    const auto& name = scene.models.back().name;
    std::cout << name << " CPU special" << std::flush;
    Camera camera;
    int emitted = 0, first = -1;
    bool registered = false;
    for (int i = 0; i < 360 * 60 && match.outcome == Outcome::Playing; ++i) {
        match.step(scene, {});
        if (match.combat.tick & 1) {
            for (auto& part : match.combat.streams) {
                if (part.owner != 1)
                    continue;
                expect(part.flame() == (name != "THUMPER"), "wrong CPU stream type");
                if (!part.age) {
                    ++emitted;
                    if (first < 0)
                        first = i;
                }
                registered |= part.registered(scene);
            }
        }
        if (renderer) {
            if (match.respawned || match.teleported)
                camera.reset();
            camera.update(scene, player, false);
            if ((first >= 0 && i - first <= 96 && (i - first) % 6 == 0) ||
                match.outcome != Outcome::Playing) {
                renderer->draw(scene, match, camera, 960, 540);
                renderer->checkFrame(960, 540);
            }
        }
    }
    std::cout << " emitted " << emitted << " segments in " << match.combat.tick / 60 << "s\n";
    expect(emitted >= (name == "THUMPER" ? 15 : 32) && registered, "CPU did not use its stream");
    expect(match.outcome == Outcome::Defeat, "CPU failed to defeat idle player");
}

// The unmodified inventory replay is in replay.cpp. Stock one round of a
// missing standard item here so every slot gets a dedicated match.
void round(Disc& disc, size_t car, int slot, Renderer* renderer) {
    auto s = loadScene(disc, 0, car, true);
    if (renderer)
        renderer->upload(s);
    // Rendered rounds mix exactly 1/60 second of stereo for each game step.
    Bytes bank;
    EffectMixer mixer;
    if (renderer && disc.contains("TM3.VAB")) {
        bank = disc.read("TM3.VAB");
        for (size_t i = 0; i < s.models.size(); ++i)
            mixer.install(i, s.models[i].specialSound);
    }
    bool stereo = false;
    Match m(s);
    auto& player = m.drivers.front();
    Pilot pilot;
    pilot.gotPickup = true;
    Camera camera;
    auto& inv = player.inventory;
    bool guns = slot < 0;
    if (!guns) {
        inv.selected = slot;
        inv.ammo[slot] = std::max(1, inv.ammo[slot]);
    }
    int fired = -1;
    bool spent = false;
    int frames = 0;
    std::cout << s.models.front().name << " " << (guns ? "GUNS" : definitions[slot].name) << std::flush;
    // Turn-taking and detours can extend a full three-life round past five minutes.
    constexpr int frameLimit = 6 * 60 * 60;
    while (m.outcome == Outcome::Playing && frames < frameLimit) {
        auto input = pilot.decide(m);
        if (guns)
            input.secondary = false;
        else if (fired < 0 && frames >= 300)
            input.secondary = true;
        bool attempt = input.secondary && player.vitals.alive() && inv.selected == slot;
        int before = guns ? 0 : inv.ammo[slot];
        m.step(s, input);
        if (guns) {
            if (fired < 0 && player.gunDelay == 8)
                fired = frames;
        } else {
            bool consumed = player.vitals.alive() && inv.ammo[slot] < before;
            if (fired < 0 && attempt && (m.combat.active(0, slot) || (consumed && inv.cooldown() > 0)))
                fired = frames;
            if (fired >= 0 && consumed)
                spent = true;
        }
        for (auto& d : m.drivers)
            expect(!d.fallen && std::isfinite(glm::length(d.position)) &&
                       std::isfinite(glm::length(d.velocity)),
                   "invalid car during arsenal match");
        if (renderer) {
            if (m.respawned || m.teleported)
                camera.reset();
            camera.update(s, player, input.lookBack);
            if (!bank.empty()) {
                mixer.step(bank, s, m, camera);
                std::array<Stereo, 44100 / 60> audio;
                mixer.mix(audio);
                for (auto pair : audio) {
                    expect(std::isfinite(pair.left) && std::isfinite(pair.right),
                           "invalid stereo sample");
                    stereo |= pair.left != pair.right;
                }
            }
            if ((fired >= 0 && frames - fired <= 120 && (frames - fired) % 6 == 0) ||
                frames % 600 == 0 || m.outcome != Outcome::Playing) {
                renderer->draw(s, m, camera, 960, 540);
                renderer->checkFrame(960, 540);
            }
        }
        ++frames;
    }
    std::cout << " fired at " << fired << " outcome " << int(m.outcome) << " in " << frames / 60
              << "s\n";
    expect(fired >= 0 && (guns || spent), "selected weapon was not used");
    expect(m.outcome != Outcome::Playing, "Hollywood timeout");
    expect(bank.empty() || stereo, "no spatial sound in rendered round");
}
} // namespace
int main(int argc, char** argv) {
    auto path = std::getenv("TM3_DATA");
    if (!path || !*path)
        return 2;
    try {
        Disc disc(path);
        std::optional<Window> window;
        std::optional<Renderer> renderer;
        if (argc > 1) {
            expect(argc == 2 && std::string_view(argv[1]) == "--render", "usage tm3_arsenal [--render]");
            expect(SDL_Init(SDL_INIT_VIDEO), "SDL video");
            window.emplace(true);
            renderer.emplace();
            testBillboardDepth(*renderer);
        }
        for (size_t i = 0; i < cars.size(); ++i)
            rainLaunch(disc, i, renderer ? &*renderer : nullptr);
        for (size_t i = 0; i < cars.size(); ++i)
            if (std::string_view(cars[i]) == "FIRE" || std::string_view(cars[i]) == "DARKSIDE" ||
                std::string_view(cars[i]) == "THUMPER") {
                streamAttack(disc, i, renderer ? &*renderer : nullptr);
                computerStream(disc, i, renderer ? &*renderer : nullptr);
            }
        for (int i = -1; i <= Mortar; ++i)
            round(disc, 0, i, renderer ? &*renderer : nullptr);
        for (size_t i = 0; i < cars.size(); ++i)
            round(disc, i, Special, renderer ? &*renderer : nullptr);
        renderer.reset();
        window.reset();
        SDL_Quit();
    } catch (const std::exception& e) {
        std::cerr << " " << e.what() << " " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }
}
