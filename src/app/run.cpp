#include "app/run.hpp"
#include "audio/effects.hpp"
#include "audio/music.hpp"
#include "input/input.hpp"
#include "render/renderer.hpp"
#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace tm3 {
class Window {
  public:
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> handle{nullptr, SDL_DestroyWindow};
    SDL_GLContext context{};
    explicit Window(bool hidden) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        handle.reset(SDL_CreateWindow("TM3-PC", 1280, 720,
                                      SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
                                          SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                          (hidden ? SDL_WINDOW_HIDDEN : 0)));
        if (!handle)
            throw std::runtime_error(SDL_GetError());
        context = SDL_GL_CreateContext(handle.get());
        if (!context)
            throw std::runtime_error(SDL_GetError());
        SDL_GL_SetSwapInterval(hidden ? 0 : 1);
    }
    ~Window() { SDL_GL_DestroyContext(context); }
};

void run(Disc& disc, size_t world, size_t car, RunOptions options) {
    bool smoke = options.smoke;
    Window window(smoke);
    auto win = window.handle.get();
    Renderer renderer;
    Pad pad;
    pad.refresh();
    std::optional<Match> match;
    Camera camera;
    Scene scene;
    Music music;
    Effects effects;
    if (options.effects)
        effects.init(disc);
    size_t currentWorld = worlds.size();
    auto load = [&]() {
        scene = loadScene(disc, world, car, !options.preview);
        renderer.upload(scene);
        effects.select(scene.models.front().vehicle.sound);
        for (size_t i = 0; i < scene.models.size(); ++i)
            effects.install(i, scene.models[i].specialSound);
        match.emplace(scene);
        if (options.music && currentWorld != world) {
            music.play(disc, world);
            currentWorld = world;
        }

        camera.reset();
        camera.update(scene, match->drivers.front(), false);
        std::string title = std::string("TM3-PC | ") + worlds[world] + " | " + cars[car];
        SDL_SetWindowTitle(win, title.c_str());
    };
    load();
    auto last = SDL_GetTicksNS();
    double elapsed = 0;
    bool paused = false;
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT)
                return;
            if (e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_GAMEPAD_REMOVED)
                pad.refresh();
            if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST)
                paused = true;
            if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
                paused = false;
            switch (pad.action(e)) {
            case Action::Quit:
                return;
            case Action::Fullscreen:
                SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
                break;
            case Action::Respawn:
                match->restart(scene);
                effects.select(scene.models.front().vehicle.sound);
                camera.reset();
                camera.update(scene, match->drivers.front(), false);
                break;
            case Action::Camera:
                camera.cycle();
                camera.update(scene, match->drivers.front(), false);
                break;
            case Action::PreviousWorld:
                world = (world + worlds.size() - 1) % worlds.size();
                load();
                break;
            case Action::NextWorld:
                world = (world + 1) % worlds.size();
                load();
                break;
            case Action::CycleItem:
                match->drivers.front().inventory.cycle(1);
                break;
            case Action::NextCar:
                car = (car + 1) % cars.size();
                load();
                break;
            case Action::None:
                break;
            }
        }
        int w, h;
        SDL_GetWindowSizeInPixels(win, &w, &h);
        auto now = SDL_GetTicksNS();
        double delta = std::min(0.1, (now - last) * 1e-9);
        last = now;
        music.update(paused && !smoke);
        if (smoke && (w <= 0 || h <= 0))
            throw std::runtime_error("No drawable framebuffer");
        if (!smoke && (paused || !w || !h)) {
            effects.update(match->drivers.front().transmission.shiftInput, true);
            SDL_Delay(32);
            continue;
        }
        auto controls = pad.read(SDL_GetKeyboardState(nullptr));
        elapsed += delta;
        while (elapsed >= Driver::dt) {
            match->step(scene, controls);
            if (match->respawned || match->teleported)
                camera.reset();
            for (auto& sound : match->combat.sounds)
                effects.trigger(sound.sample, sound.pitch,
                                glm::distance(sound.position, match->drivers.front().position));
            if (match->collected)
                effects.collect();
            camera.update(scene, match->drivers.front(), controls.lookBack);
            elapsed -= Driver::dt;
        }
        effects.update(match->drivers.front().transmission.shiftInput, false,
                       match->drivers.front().vitals.alive() && match->outcome == Outcome::Playing);
        renderer.draw(scene, *match, camera, w, h);
        if (smoke) {
            renderer.checkFrame(w, h);
            for (int i = 0; i < 4; i++) {
                camera.cycle();
                camera.update(scene, match->drivers.front(), i == 3);
                renderer.draw(scene, *match, camera, w, h);
                renderer.checkFrame(w, h);
            }
            if (music.playing())
                SDL_Log("CD audio stream active");
            return;
        }
        SDL_GL_SwapWindow(win);
        auto frameTime = SDL_GetTicksNS() - now;
        if (frameTime < 8000000)
            SDL_DelayNS(8000000 - frameTime);
    }
}
} // namespace tm3
