#include "game/battle/combat.hpp"
#include "game/battle/vehicle_frame.hpp"
#include <algorithm>

namespace tm3 {
// updateMapSprite expands the base through the zero growth update.
bool WheelSpray::advance(const WheelSprite& sprite) {
    height += growth;
    if (growth >= 0)
        width += 129;
    else if (height < 0)
        return false;
    growth -= 16;
    if (ticks != -1 && --ticks < 0) {
        ticks = sprite.delay;
        frame = (frame + 1) % sprite.frames.size();
    }
    visible = true;
    return true;
}

// vehicle_wheel_update.c visits the four contacts clockwise. Only a
// grounded wheel with a model part and sufficient speed spends its cooldown.
bool Combat::sprayWheels(const Scene& s, Driver& d) {
    bool wet = false;
    const auto& car = s.models[d.model];
    auto& suspension = d.suspension;
    for (int wheel = 0; wheel < 4; ++wheel) {
        int part = ContactResponse::wheelPart[wheel];
        int material = suspension.spriteMaterial[part];
        if (material < 0 || !suspension.supported[part])
            continue;
        auto model = std::find_if(car.parts.begin(), car.parts.end(),
                                  [part](const Part& p) { return p.kind == part; });
        if (model == car.parts.end())
            continue;
        auto motion = consoleVector(d.velocity * 4096.f);
        if (d.response.active)
            motion += consoleVector(d.chassisBasis() * worldVector(d.response.points[wheel].velocity));
        int speed = vectorLength((motion + 2048) >> 12);
        if (speed < 0x601)
            continue;
        auto& cooldown = suspension.spriteCooldown[part];
        if (cooldown) {
            --cooldown;
            continue;
        }
        cooldown = 5;
        const auto& sprite = s.wheelSprites[material];
        wet |= sprite.surface == 3;
        auto local = model->pivot;
        local.y += d.wheelTravel(part) - car.vehicle.radii[part];
        auto position = worldVector(VehicleFrame(d).world(consoleVector(local)));

        // initializeMapSprite stores dimensions in sixteenths of a world unit.
        int frame = randomParticle() % sprite.frames.size();
        int ticks = sprite.frames.size() > 1 ? sprite.delay : -1;
        sprays.push_back({position, material, s.shadeAt(position) * 17, std::clamp(speed, 128, 768),
                          std::clamp(speed / 4, 512, 1280), std::min(speed / 8 + 40, 160), frame, ticks,
                          bool(randomParticle() % 2)});
        if (sprite.soundCount > 0)
            sounds.push_back({sprite.firstSound + randomParticle() % sprite.soundCount,
                              SoundEvent::defaultPitch, position});
    }
    return wet;
}
} // namespace tm3
