#include "game/drive.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace tm3 {
vec3 Driver::forward() const { return {std::sin(yaw), 0, -std::cos(yaw)}; }

void Driver::reset(const Scene& s, size_t slot) {
    *this = Driver{};
    spawn = slot % s.spawns.size();
    auto start = s.spawns[spawn];
    position = start.position;
    yaw = std::atan2(start.direction.x, -start.direction.z);
    auto a = position, b = position;
    a.y = 16384;
    b.y = -16384;
    auto hit = trace(s, a, b);
    if (!hit.found)
        throw std::runtime_error("No ground at spawn");
    position = glm::mix(a, b, hit.fraction);
    up = hit.normal;
}

void Driver::step(const Scene& s, Controls controls) {
    // TM3Decomp updateVehicleDrive: signed steer -> 4096-unit circle,
    // throttle -> interpolated drive torque. Tire forces are provisional.
    int angle = (controls.steer * 0x998000 + 0x20000) >> 18;
    float target = angle * (2 * std::numbers::pi_v<float> / 4096);
    steering += std::clamp(target - steering, -0.085f, 0.085f);
    float acceleration = transmission.step(s.vehicle, controls, speed);
    if (controls.brake || (!transmission.boosting && controls.throttle == controls.reverse)) {
        float drag = dt * (controls.brake ? 7200 : 1100);
        speed -= std::clamp(speed, -drag, drag);
    } else
        speed += acceleration * dt;
    speed = std::clamp(speed, -2600.f, 6200.f);
    yaw += steering * std::clamp(speed / 750.f, -1.f, 1.f) * 2.25f * dt;
    float travel = speed * dt;
    for (int i = 0; i < 4; i++)
        spin[i] = std::remainder(spin[i] - travel / s.vehicle.radii[i], 2 * std::numbers::pi_v<float>);
    vec3 motion = travel * forward();
    // Probe from the body to the leading bumper before moving.
    vec3 lift{0, 82, 0};
    if (travel != 0) {
        auto wall = trace(s, position + lift,
                          position + lift + motion + std::copysign(s.extent.z, travel) * forward());
        if (wall.found && wall.normal.y < 0.55f) {
            motion -= wall.normal * glm::dot(motion, wall.normal);
            speed *= 0.6f;
        }
    }
    vec3 next = position + motion;
    fall += 4800.f * dt;
    vec3 bottom = next - vec3(0, fall * dt + 35, 0);
    auto surface = trace(s, next + lift, bottom);
    if (surface.found && surface.normal.y > 0.4f) {
        next = glm::mix(next + lift, bottom, surface.fraction);
        up = glm::normalize(glm::mix(up, surface.normal, 0.24f));
        fall = 0;
    } else
        next.y -= fall * dt;
    position = next;
    if (position.y < -16000 || fall > 8000)
        reset(s, spawn);
}
} // namespace tm3
