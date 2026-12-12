#include "app/check.hpp"
#include "app/run.hpp"
#include "assets/scene.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace tm3;
void usage() {
    std::cout
        << "tm3 --data PATH [--world NAME] [--car NAME] [--preview] [--no-music] [--no-sfx] [--check | "
           "--smoke-test]\n"
           "PATH can be a US v1.1 CUE, data BIN, ISO or extracted directory.\n"
           "You can also set TM3_DATA.\nWorlds:";
    for (auto w : worlds)
        std::cout << " " << w;
    std::cout << "\nCars:";
    for (auto c : cars)
        std::cout << " " << c;
    std::cout << "\nWASD / arrows to drive, Space to brake, R to restart, Esc to quit.\n"
                 "V cycles views, B looks back, Shift activates turbo, J jumps, Tab cycles items.\n"
                 "Hold Left Alt with arrows or Back/View with the D-pad for energy commands.\n"
                 "Ctrl fires guns, F uses the selected item. Q/E change world, C changes car, F11 "
                 "toggles fullscreen.\n";
}
size_t lookup(const auto& names, std::string_view value) {
    auto it = std::find(names.begin(), names.end(), value);
    if (it == names.end())
        throw std::runtime_error("Unknown selection: " + std::string(value));
    return it - names.begin();
}

} // namespace
int main(int argc, char** argv) {
    try {
        const char* path = std::getenv("TM3_DATA");
        size_t world = 0, car = 0;
        bool verify = false;
        RunOptions options;
        for (int i = 1; i < argc; i++) {
            std::string_view arg = argv[i];
            if (arg == "--help") {
                usage();
                return 0;
            } else if (arg == "--preview")
                options.preview = true;
            else if (arg == "--no-music")
                options.music = false;
            else if (arg == "--no-sfx")
                options.effects = false;
            else if (arg == "--check")
                verify = true;
            else if (arg == "--smoke-test")
                options.smoke = true;
            else if (arg == "--data" && i + 1 < argc)
                path = argv[++i];
            else if (arg == "--world" && i + 1 < argc)
                world = lookup(worlds, argv[++i]);
            else if (arg == "--car" && i + 1 < argc)
                car = lookup(cars, argv[++i]);
            else
                throw std::runtime_error("Unknown or incomplete option: " + std::string(arg));
        }
        if (options.smoke && verify)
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
        run(disc, world, car, options);
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "tm3: " << e.what() << "\n";
        SDL_Quit();
        return 1;
    }
}
