#include "app/run.hpp"
#include "game/drive.hpp"
#include <SDL3/SDL.h>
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
