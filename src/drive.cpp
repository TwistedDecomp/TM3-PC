#include "drive.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace tm3 {
// Front-face segment test against the authored convex collision polygons.
// Like projectSegmentOntoFace mode 0, return only the nearest intersection.
Hit trace(const Scene& s, vec3 from, vec3 to) {
    Hit hit;
    for (const Face& f : s.collision) {
        float den = glm::dot(to - from, f.normal);
        if (den >= 0)
            continue;
        float t = glm::dot(f.vertices[0] - from, f.normal) / den;
        if (t < 0 || t > hit.fraction)
            continue;
        auto p = glm::mix(from, to, t);
        bool inside = true;
        for (int i = 0; i < f.count; i++) {
            auto a = f.vertices[i], b = f.vertices[(i + 1) % f.count];
            if (glm::dot(glm::cross(b - a, p - a), f.normal) < -0.01f) {
                inside = false;
                break;
            }
        }
        if (inside)
            hit = {t, f.normal, true};
    }
    return hit;
}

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
    int pedal = controls.throttle - controls.reverse;
    auto torque =
        s.baseTorque + (((int64_t(s.initialTorque) - s.baseTorque) * std::abs(pedal) * 4 + 32) >> 6);
    float accel = torque / 6400.f;
    if (controls.brake || pedal == 0) {
        float drag = dt * (controls.brake ? 7200 : 1100);
        speed -= std::clamp(speed, -drag, drag);
    } else {
        speed += std::copysign(accel, pedal) * dt * (speed * pedal < 0 ? 2.f : 1.f);
    }
    speed = std::clamp(speed, -1600.f, 4200.f);
    yaw += steering * std::clamp(speed / 750.f, -1.f, 1.f) * 2.25f * dt;
    float travel = speed * dt;
    spin = std::remainder(spin - travel / s.wheelRadius, 2 * std::numbers::pi_v<float>);
    vec3 motion = travel * forward();
    // Probe from the body to the leading bumper before moving.
    vec3 lift{0, 82, 0};
    if (travel != 0) {
        auto wall = trace(s, position + lift,
                          position + lift + motion + std::copysign(140.f, travel) * forward());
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
