#include "game/camera.hpp"
#include <algorithm>
#include <cmath>

namespace tm3 {
namespace {
constexpr vec3 vertical{0, 1, 0};
// The in-car branch bypasses the chase tables in camera_view_tables.c.
constexpr float height[]{0, 160, 200, 270};
constexpr float distance[]{0, 520, 580, 640};

vec3 clearGround(const Scene& s, vec3 p, float clearance) {
    auto end = p - vertical * clearance;
    auto hit = trace(s, p, end);
    if (hit.found)
        p.y += clearance * (1 - hit.fraction);
    return p;
}

// Project a blocked chase endpoint along the wall. A corner may need
// another pass. Fall back to a direct clip after four hits.
vec3 resolveChase(const Scene& s, vec3 pivot, vec3 target) {
    auto end = target;
    for (int i = 0; i < 4; i++) {
        auto hit = trace(s, pivot, end);
        if (!hit.found)
            return end;
        auto point = glm::mix(pivot, end, hit.fraction);
        end += hit.normal * (8.f + glm::dot(point - end, hit.normal));
    }
    auto hit = trace(s, pivot, target);
    return glm::mix(pivot, target, hit.fraction * 0.94f);
}
} // namespace
void Camera::reset() { initialized = false; }

void Camera::cycle() {
    view = static_cast<View>((static_cast<int>(view) + 1) % 4);
    reset();
}

void Camera::update(const Scene& scene, const Driver& car, bool lookBack) {
    auto heading = car.forward();
    const vec3 pivot = car.position + car.up * 96.f;
    bool snap = !initialized || reversed != lookBack || glm::distance(pivot, lastPivot) > 512;
    initialized = true;
    lastPivot = pivot;
    reversed = lookBack;
    if (view == View::InCar) {
        up = car.bodyBasis()[1];
        forward = glm::normalize(car.aimAxis());
        if (lookBack)
            forward = -forward;
        eye = clearGround(scene, car.bodyOrigin() + up * 96.f - forward * 96.f,
                          64.f + 16.f * (1.f - up.y));
        return;
    }
    auto index = static_cast<int>(view);
    float reach = distance[index];
    if (lookBack) {
        eye = pivot + heading * reach + vertical * 192.f;
    } else {
        auto behind = -heading;
        if (!snap) {
            // Carry the previous horizontal direction through a turn. Convert
            // the original 30 Hz chase correction to the 60 Hz drive step.
            auto offset = eye - pivot;
            offset.y = 0;
            if (glm::length(offset) > 1) {
                auto previous = glm::normalize(offset);
                float turn =
                    std::atan2(glm::cross(previous, behind).y, glm::dot(previous, behind)) * 0.105f;
                behind = {previous.x * std::cos(turn) + previous.z * std::sin(turn), 0,
                          previous.z * std::cos(turn) - previous.x * std::sin(turn)};
            }
        }
        auto desired = pivot + behind * reach;
        desired.y = std::max(pivot.y + 68.f, car.position.y + height[index]);
        if (!snap)
            desired.y = std::max(pivot.y + 68.f, glm::mix(eye.y, desired.y, 0.18f));
        eye = clearGround(scene, desired, height[index]);
    }
    eye = resolveChase(scene, pivot, eye);
    // A wall directly behind the car can put the eye above the pivot.
    // Keep a horizontal reference so lookAt never receives parallel axes.
    vec3 aim = pivot - eye;
    if (std::hypot(aim.x, aim.z) < 1)
        aim = lookBack ? -heading : heading;
    forward = glm::normalize(aim);
    up = vertical;
}
} // namespace tm3
