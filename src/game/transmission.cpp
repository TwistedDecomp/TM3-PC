#include "game/transmission.hpp"
#include <algorithm>
#include <cmath>

namespace tm3 {
float Transmission::step(const DriveSettings& car, Controls controls, float speed, bool computer) {
    // Gear selection and hysteresis from updateVehicleContactRecovery.
    if (controls.reverse > controls.throttle)
        gear = 0;
    else if (gear == 0)
        gear = 2;
    else if (shiftInput >= 0x4cc && gear < 5)
        ++gear;
    else if (shiftInput < 0x2cd && gear > 2)
        --gear;

    // Approximate wheel angular velocity from road speed until individual
    // tire contacts supply slip. All Rev 1 vehicles drive both axles.
    float angular = 0;
    for (float radius : car.radii)
        angular -= speed * 1024.f / radius;
    float ratio = car.ratios[gear] / 4096.f;
    gearSpeed += (angular * ratio - gearSpeed) * (12.f / 60.f);
    auto scaled = (int64_t(car.initialTorque) * (0x40000000 / car.wheelScale) + 0x20000) >> 18;
    auto perWheel = 0x40000000 / std::max<int64_t>(1, scaled) / 8;
    shiftInput = int(std::min(4096.f, std::round(std::abs(gearSpeed) * perWheel / 65536.f)));

    // vehicle_drive_update.c drains 20 per tick only for player vehicles.
    // A CPU can still extinguish itself after a long pursuit.
    boosting = controls.turbo && energy >= (computer ? 1 : 10) && !controls.brake;
    if (!computer && controls.turbo && !controls.brake)
        energy = std::max(0, energy - 10);
    auto pedal = std::abs(controls.throttle - controls.reverse);
    auto torque = car.baseTorque + (((int64_t(car.initialTorque) - car.baseTorque) * pedal + 8) >> 4);
    if (boosting)
        torque = (int64_t(car.initialTorque) * car.turboScale + 2048) >> 12;
    if (controls.brake || (!boosting && pedal == 0))
        return 0;
    // Apply gear torque and wheel speed feedback from wheel_friction_update.
    // Converting wheel torque to chassis acceleration is still provisional.
    float wheelTorque = torque * ratio - car.wheelScale * ratio * ratio * angular / 4096.f;
    return std::clamp(-wheelTorque / 35000.f, -8500.f, 8500.f);
}
} // namespace tm3
