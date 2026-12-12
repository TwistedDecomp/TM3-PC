#include "game/physics/response.hpp"
#include "game/physics/contacts.hpp"
#include <algorithm>
#include <cmath>

namespace tm3 {
namespace {
using glm::ivec3;
using Vectors = std::array<ivec3, 8>;

int multiply(int a, int b, int shift) { return int((int64_t(a) * b + (1 << (shift - 1))) >> shift); }
ivec3 scale(ivec3 v, int factor, int shift = 12) {
    return {multiply(v.x, factor, shift), multiply(v.y, factor, shift), multiply(v.z, factor, shift)};
}
int project(ivec3 v, ivec3 n) {
    int64_t sum = 0;
    for (int i = 0; i < 3; ++i)
        sum += int64_t(v[i]) * n[i];
    return int((sum + 2048) >> 12);
}
// normalizeVec32To16 uses the full sum of squares and a truncated
// reciprocal. The GTE's 16-bit normalization would discard the high bits.
int length32(ivec3 v) {
    int64_t sum = 0;
    for (int i = 0; i < 3; ++i)
        sum += int64_t(v[i]) * v[i];
    return int(std::sqrt(double(sum)));
}
ivec3 direction(ivec3 v, int length) { return length ? scale(v, 0x40000000 / length, 18) : ivec3{}; }
int accelerationScale(int mass) { return multiply(0x40000000 / mass, 0x2222, 18); }

Vectors restPoints(const CarModel& car) {
    auto front = upperContacts(car, false), back = upperContacts(car, true);
    Vectors rest{front[0], front[1], back[1], back[0], back[0], back[1], front[1], front[0]};
    for (int i = 0; i < 4; ++i)
        rest[i].y = -int(car.collisionBox().low.y);
    for (auto& point : rest)
        point *= 4096;
    return rest;
}

// applyVehicleContactSprings links all 28 pairs. The four suspension
// springs resolve extension along the chassis down axis and shear separately.
ivec3 spring(ivec3 separation, ivec3 speed, int rest, bool suspension) {
    if (!suspension) {
        int length = length32(separation);
        auto n = direction(separation, length);
        int damping = multiply(0x200, project(speed, n), 12);
        return scale(n, -8 * (length - rest) - damping);
    }
    int vertical = -8 * (separation.y - rest) - multiply(0x400, speed.y, 12);
    separation.y = speed.y = 0;
    int length = length32(separation), rate = length32(speed);
    return ivec3(0, vertical, 0) + scale(direction(separation, length), -8 * length) +
           scale(direction(speed, rate), -multiply(0x200, rate, 12));
}

void applySprings(ContactResponse& response, const DriveSettings& settings, const Vectors& rest) {
    Vectors forces{};
    auto& points = response.points;
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < i; ++j) {
            auto delta = rest[j] - rest[i];
            auto separation = delta + points[j].offset - points[i].offset;
            auto speed = points[j].velocity - points[i].velocity;
            auto force = spring(separation, speed, length32(delta), i + j == 7);
            forces[i] -= force;
            forces[j] += force;
        }
    }
    int wheel = accelerationScale(settings.wheelMass), body = accelerationScale(settings.bodyMass);
    for (int i = 0; i < 8; ++i)
        points[i].springStep = scale(forces[i], i < 4 ? wheel : body, 18);
}

// Translation and yaw are integrated by the PC driver. Remove their
// components from the relative motion, including drift due to Q12 rounding.
void removeRigidMotion(ContactResponse& response, const Vectors& rest, const DriveSettings& settings,
                       ivec3 ContactResponse::Point::* field) {
    auto center = (rest[0] + rest[2]) / 2;
    glm::dvec3 sum{};
    double moment = 0, inertia = 0;
    for (int i = 0; i < 8; ++i) {
        auto arm = glm::dvec3(rest[i] - center);
        auto v = glm::dvec3(response.points[i].*field);
        double mass = i < 4 ? settings.wheelMass : settings.bodyMass;
        sum += v * mass;
        moment += mass * (arm.z * v.x - arm.x * v.z);
        inertia += mass * (arm.z * arm.z + arm.x * arm.x);
    }
    auto translation = sum / (4.0 * (settings.wheelMass + settings.bodyMass));
    double rate = inertia ? moment / inertia : 0;
    for (int i = 0; i < 8; ++i) {
        auto arm = rest[i] - center;
        auto rotation = glm::dvec3(rate * arm.z, 0, -rate * arm.x);
        response.points[i].*field -= ivec3(glm::round(translation + rotation));
    }
}

// The original wheel contacts run clockwise from front left. CAR parts
// and the PC suspension probes use the left rear before the right rear.
constexpr int wheelPart[]{0, 1, 3, 2};

// Keep the PC steering angle. The upper face supplies the independent
// pitch, roll and origin shift used by vehicle_wheel_update.c.
void pose(ContactResponse& response, const Vectors& rest) {
    auto& points = response.points;
    ivec3 center{};
    for (int i = 4; i < 8; ++i)
        center += points[i].offset;
    center /= 4;
    auto edge = [&](int a, int b) { return (rest[a] - rest[b] + points[a].offset - points[b].offset); };
    auto front = edge(7, 4) + edge(6, 5);
    auto side = edge(6, 7) + edge(5, 4);
    // Steering already contributes the yaw to both axles.
    front.x = 0;
    side.z = 0;
    auto forward = worldVector(direction(front, length32(front)));
    auto right = worldVector(direction(side, length32(side)));
    auto up = glm::cross(right, forward);
    if (up.y <= 0 || front.z <= 0 || side.x <= 0) {
        response = {};
        return;
    }
    up = glm::normalize(up);
    forward = glm::normalize(forward);
    response.basis = {glm::cross(forward, up), up, -forward};
    float height = (rest[0].y - rest[7].y) / 4096.f;
    response.origin = worldVector(center) / 4096.f + (vec3(0, 1, 0) - up) * height;
}
} // namespace

vec3 ContactResponse::apply(const DriveSettings& settings, const glm::mat3& chassis, vec3 impulse) {
    auto force = consoleVector(impulse * 4096.f);
    int wheelMass = settings.wheelMass, bodyMass = settings.bodyMass;
    auto wheel = scale(force, accelerationScale(wheelMass), 18);
    auto body = scale(force, accelerationScale(bodyMass), 18);
    // Split the translation at the center of mass. Adding the relative
    // velocity back to each contact recovers its original rounded response.
    ivec3 common;
    for (int i = 0; i < 3; ++i)
        common[i] =
            int((int64_t(wheel[i]) * wheelMass + int64_t(body[i]) * bodyMass) / (wheelMass + bodyMass));
    if (wheel != body) {
        auto local = glm::transpose(chassis);
        auto wheels = consoleVector(local * worldVector(wheel - common));
        auto roof = consoleVector(local * worldVector(body - common));
        for (int i = 0; i < 8; ++i)
            points[i].velocity += i < 4 ? wheels : roof;
        active = true;
    }
    return worldVector(common) / 4096.f;
}

void ContactResponse::advance(const CarModel& car, const std::array<bool, 4>& supported) {
    if (!active)
        return;
    auto rest = restPoints(car);
    if (!halfStep) {
        // A shot fired at the end of this tick still inherits the velocities
        // before the next spring acceleration in updateVehicleDrive.
        for (auto& point : points)
            point.velocity += point.springStep;
        removeRigidMotion(*this, rest, car.vehicle, &Point::velocity);
    }
    for (auto& point : points) {
        auto step = scale(point.velocity, 0x2222, 18);
        point.offset += halfStep ? step - step / 2 : step / 2;
    }
    // A wheel supported by the road cannot move down through its probe.
    // Project out the inward velocity as in resolveContactPointCollision.
    for (int i = 0; i < 4; ++i) {
        auto& wheel = points[i];
        if (supported[wheelPart[i]] && wheel.offset.y > 0) {
            wheel.offset.y = 0;
            wheel.velocity.y = std::min(0, wheel.velocity.y);
        }
    }
    removeRigidMotion(*this, rest, car.vehicle, &Point::offset);
    halfStep = !halfStep;
    pose(*this, rest);
    if (!active || halfStep)
        return;
    // Drop residual motion once both position and velocity round to zero
    // on every axis. This also bounds drift from rounding mass ratios.
    for (const auto& point : points) {
        if (glm::any(glm::greaterThanEqual(glm::abs(point.offset), ivec3(2048))) ||
            glm::any(glm::greaterThanEqual(glm::abs(point.velocity), ivec3(2048)))) {
            applySprings(*this, car.vehicle, rest);
            return;
        }
    }
    *this = {};
}

float ContactResponse::wheelTravel(int part) const {
    // Model parts 2 and 3 are reversed in vehicleWheelModelParts.
    int wheel = wheelPart[part];
    return (points[7 - wheel].offset.y - points[wheel].offset.y) / 4096.f;
}
} // namespace tm3
