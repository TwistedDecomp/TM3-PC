#include "assets/mesh.hpp"
#include <algorithm>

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
    loadEffects(s, terrain);
    s.navigation = loadNavigation(terrain);
    // Each car's texture upload may reuse the same GPU addresses.
    // Keep a separate VRAM layer for each resident model.
    s.models.clear();
    auto add = [&](size_t index) {
        auto& m = s.models.emplace_back();
        m.vram = s.vram;
        loadCar(m, disc.read(std::string("CARS/") + cars.at(index) + ".CAR"), cars.at(index));
        File ter{terrain};
        size_t settings = ter.u32(8);
        if (settings != ter.u32(12)) {
            auto& spec = m.vehicle;
            spec.actionInterval = spec.actionInterval * ter.i16(settings + 264) / 4096;
            int divisor = ter.i16(settings + 266);
            if (divisor > 0)
                spec.alternateActionInterval = spec.actionInterval * 4096 / divisor;
            spec.pathInterval = ter.u16(settings + 280);
            int64_t sum = 0;
            for (size_t i = 0; i < 12; ++i) {
                int32_t product = int32_t(uint32_t(spec.weights[i]) * ter.u32(settings + 24 + i * 20));
                spec.weights[i] = std::max(0, product / 100);
                sum += spec.weights[i];
                int total = 0;
                std::array<int, 16> odds{};
                for (size_t j = 0; j < 16; ++j) {
                    odds[j] = spec.actions[i][j] * ter.u8(settings + 28 + i * 20 + j) / 100;
                    total += odds[j];
                }
                for (size_t j = 0; j < 16; ++j)
                    spec.actions[i][j] = total ? odds[j] * 100 / total : 0;
            }
            for (auto& weight : spec.weights)
                weight = sum ? int64_t(weight) * 100 / sum : 0;
        }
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
