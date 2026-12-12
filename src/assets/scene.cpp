#include "assets/mesh.hpp"

namespace tm3 {
Scene loadScene(Disc& disc, size_t world, size_t car) {
    Scene s;
    std::string path = std::string("WORLDS/") + worlds.at(world);
    auto image = disc.read(path + ".IMG");
    File f{image};
    upload(s, f, f.u32(0));
    if (f.u32(4) != f.u32(8))
        upload(s, f, f.u32(4));
    upload(s, f, f.u32(8));
    loadTerrain(s, disc.read(path + ".TER"));
    loadCar(s, disc.read(std::string("CARS/") + cars.at(car) + ".CAR"), cars.at(car));
    return s;
}
} // namespace tm3
