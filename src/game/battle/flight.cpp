#include "game/battle/flight.hpp"
#include "game/battle/combat.hpp"
#include <cmath>
namespace tm3 {
vec3 mountPosition(const CarModel& car, const Driver& driver, Mount mount) {
    auto right = glm::normalize(glm::cross(driver.forward(), driver.up));
    auto basis = glm::mat3(right, driver.up, glm::cross(right, driver.up));
    return driver.position + basis * car.mounts[size_t(mount)];
}

void contactImpulse(const CarModel& car, Driver& driver, vec3 impulse) {
    // vehicle_contact_setup.c and motion_step.c distribute the same Q12 impulse
    // to four wheel and four body contacts. Use their mean velocity change.
    auto& body = car.vehicle;
    float scale = (4096.f / body.wheelMass + 4096.f / body.bodyMass) * .5f;
    driver.velocity += impulse * (scale * (0x2222 / 262144.f));
}

vec3 flightStep(vec3 velocity) {
    // advanceBulletFlight uses a rounded Q12 displacement every console tick.
    // Split it evenly across two PC steps without adding a second rounding.
    return glm::floor(velocity * (136.f / 4096) + .5f) * .5f;
}

void levelRain(Shot& shot) {
    // updateSteeringProjectile corrects toward the missile's own horizontal axis.
    auto velocity = shot.velocity;
    auto flat = vec3(velocity.x, 0, velocity.z);
    if (glm::dot(flat, flat) < .001f)
        return;
    auto direction = glm::normalize(velocity) + glm::normalize(flat) * (0x300 / 4096.f);
    shot.velocity = glm::normalize(direction) * glm::length(velocity);
}
} // namespace tm3
