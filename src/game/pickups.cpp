#include "game/pickups.hpp"
#include <numbers>

namespace tm3 {
Pickups::Pickups(const Scene& scene) {
    for (auto& spawn : scene.turboSpawns)
        states.push_back({spawn.position, spawn.respawnTicks});
}

bool Pickups::step(const Scene& scene, Driver& driver) {
    auto right = glm::normalize(glm::cross(driver.forward(), driver.up));
    auto forward = glm::cross(driver.up, right);
    bool collected = false;
    for (auto& item : states) {
        if (item.remaining != 0) {
            if (item.remaining > 0)
                --item.remaining;
            continue;
        }
        constexpr float turn = 2 * std::numbers::pi_v<float>;
        item.angle += turn * 100 / 4096;
        if (item.angle >= turn)
            item.angle -= turn;
        // Test the 40-unit pickup sphere against the oriented vehicle box.
        vec3 d = item.position - driver.position;
        vec3 local{glm::dot(d, right), glm::dot(d, driver.up), glm::dot(d, forward)};
        vec3 nearest = glm::clamp(local, vec3(-scene.extent.x, 0, -scene.extent.z), scene.extent);
        if (glm::distance(local, nearest) > 40)
            continue;
        driver.transmission.energy = Transmission::capacity;
        item.remaining = item.respawnTicks < 0 ? -1 : 2 * (item.respawnTicks + 1);
        collected = true;
    }
    return collected;
}
} // namespace tm3
