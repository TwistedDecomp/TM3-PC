#include "music.hpp"
#include "renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace {
using namespace tm3;
void usage() {
    std::cout << "tm3 --data PATH [--world NAME] [--car NAME] [--no-music] [--check | --smoke-test]\n"
                 "PATH can be a US v1.1 CUE, data BIN, ISO or extracted directory.\n"
                 "You can also set TM3_DATA.\nWorlds:";
    for (auto w : worlds)
        std::cout << " " << w;
    std::cout << "\nCars:";
    for (auto c : cars)
        std::cout << " " << c;
    std::cout << "\nWASD / arrows to drive, Space to brake, R to respawn, Esc to quit.\n"
                 "Q/E change world, C changes car, F11 toggles fullscreen.\n";
}
size_t lookup(const auto& names, std::string_view value) {
    auto it = std::find(names.begin(), names.end(), value);
    if (it == names.end())
        throw std::runtime_error("Unknown selection: " + std::string(value));
    return it - names.begin();
}

void check(Disc& disc) {
    for (size_t i = 0; i < cars.size(); i++) {
        auto s = loadScene(disc, i % worlds.size(), i);
        Driver d;
        for (size_t j = 0; j < s.spawns.size(); j++)
            d.reset(s, j);
        d.reset(s, 0);
        auto start = d.position;
        for (int j = 0; j < 120; j++) {
            d.step(s, {4, 15});
            if (j == 59 && glm::distance(start, d.position) < 1)
                throw std::runtime_error("Car failed to move from spawn");
        }
        if (!std::isfinite(glm::length(d.position)) || !std::isfinite(glm::length(d.up)))
            throw std::runtime_error("Invalid simulation state");
        std::cout << worlds[i % worlds.size()] << " " << s.terrain.size() / 3 << " terrain triangles, "
                  << s.spawns.size() << " spawns, " << cars[i] << " " << s.car.size() / 3
                  << " car triangles\n";
    }
}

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

void run(Disc& disc, size_t world, size_t car, bool smoke, bool audio) {
    Window window(smoke);
    auto win = window.handle.get();
    Renderer renderer;
    Pad pad;
    pad.refresh();
    Driver driver;
    Scene scene;
    Music music;
    size_t currentWorld = worlds.size();
    auto load = [&]() {
        scene = loadScene(disc, world, car);
        renderer.upload(scene);
        if (audio && currentWorld != world) {
            music.play(disc, world);
            currentWorld = world;
        }
        driver.reset(scene, 0);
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
            bool key = e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat;
            bool button = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && pad.active(e.gbutton.which);
            if (!key && !button)
                continue;
            auto k = key ? e.key.scancode : SDL_SCANCODE_UNKNOWN;
            int b = button ? e.gbutton.button : -1;
            if (k == SDL_SCANCODE_ESCAPE || b == SDL_GAMEPAD_BUTTON_BACK)
                return;
            if (k == SDL_SCANCODE_F11)
                SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
            if (k == SDL_SCANCODE_R || b == SDL_GAMEPAD_BUTTON_START)
                driver.reset(scene, driver.spawn + 1);
            bool prev = k == SDL_SCANCODE_Q || b == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
            bool next = k == SDL_SCANCODE_E || b == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
            if (prev || next) {
                world = (world + worlds.size() + (next ? 1 : -1)) % worlds.size();
                load();
            }
            if (k == SDL_SCANCODE_C || b == SDL_GAMEPAD_BUTTON_NORTH) {
                car = (car + 1) % cars.size();
                load();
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
            SDL_Delay(32);
            continue;
        }
        auto controls = pad.read(SDL_GetKeyboardState(nullptr));
        elapsed += delta;
        while (elapsed >= Driver::dt) {
            driver.step(scene, controls);
            elapsed -= Driver::dt;
        }
        renderer.draw(scene, driver, w, h);
        if (smoke) {
            renderer.checkFrame(w, h);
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
} // namespace
int main(int argc, char** argv) {
    try {
        const char* path = std::getenv("TM3_DATA");
        size_t world = 0, car = 0;
        bool smoke = false, verify = false, audio = true;
        for (int i = 1; i < argc; i++) {
            std::string_view arg = argv[i];
            if (arg == "--help") {
                usage();
                return 0;
            } else if (arg == "--no-music")
                audio = false;
            else if (arg == "--check")
                verify = true;
            else if (arg == "--smoke-test")
                smoke = true;
            else if (arg == "--data" && i + 1 < argc)
                path = argv[++i];
            else if (arg == "--world" && i + 1 < argc)
                world = lookup(worlds, argv[++i]);
            else if (arg == "--car" && i + 1 < argc)
                car = lookup(cars, argv[++i]);
            else
                throw std::runtime_error("Unknown or incomplete option: " + std::string(arg));
        }
        if (smoke && verify)
            throw std::runtime_error("Choose either --check or --smoke-test");
        if (!path || !*path) {
            usage();
            return 2;
        }
        Disc disc(path);
        if (verify) {
            check(disc);
            return 0;
        }
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
            throw std::runtime_error(SDL_GetError());
        run(disc, world, car, smoke, audio);
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "tm3: " << e.what() << "\n";
        SDL_Quit();
        return 1;
    }
}
