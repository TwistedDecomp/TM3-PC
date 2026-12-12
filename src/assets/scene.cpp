#include "assets/mesh.hpp"

namespace tm3 {
Scene loadScene(Disc& disc, size_t world, size_t car, bool battle) {
    Scene s;
    std::string path = std::string("WORLDS/") + worlds.at(world);
    auto image = disc.read(path + ".IMG");
    File f{image};
    upload(s, f, f.u32(0));
    if (f.u32(4) != f.u32(8))
        upload(s, f, f.u32(4));
    upload(s, f, f.u32(8));
    auto terrain = disc.read(path + ".TER");
    loadTerrain(s, terrain);
    s.navigation = loadNavigation(terrain);
    // Each car's texture upload may reuse the same GPU addresses.
    // Keep a separate VRAM layer for each resident model.
    s.models.clear();
    auto add = [&](size_t index) {
        auto& m = s.models.emplace_back();
        m.vram = s.vram;
        loadCar(m, disc.read(std::string("CARS/") + cars.at(index) + ".CAR"), cars.at(index));
    };
    add(car);
    if (battle && world == 0) {
        for (size_t candidate : {3, 14, 9}) {
            if (candidate != car)
                add(candidate);
            if (s.models.size() == 3)
                break;
        }
    }
    return s;
}
} // namespace tm3
