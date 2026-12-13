#pragma once
#include "game/battle/fixed.hpp"
#include "game/inventory.hpp"
#include "game/physics/response.hpp"
#include "game/suspension.hpp"
#include "game/transmission.hpp"
#include "game/vitals.hpp"
#include <algorithm>
#include <optional>
#include <vector>
namespace tm3 {
struct Driver {
    vec3 position{}, up{0, 1, 0};
    float yaw = 0, speed = 0, steering = 0;
    vec3 velocity{}, pendingImpulse{};
    std::optional<vec3> lastStepOrigin, frameOrigin;
    std::optional<vec3> navigationPosition;
    glm::ivec3 frameTravel() const;
    // Rotational component of contacts 7 (left) and 6 (right), in console Q12.
    std::array<glm::ivec3, 2> frontMotion{};
    struct Animation {
        unsigned frames = 0, drillVoice = 0;
        int drillSpeed = 0, drillAngle = 0;
        int selection() const { return 4 + ((frames / 6) % 2); }
    } parts;
    struct DrillPose {
        RotationQ12 rotation;
        int halfHeight;
        size_t owner;
        bool held = true;
    };
    std::optional<DrillPose> drillPose;
    ContactResponse response;
    glm::mat3 chassisBasis() const;
    vec3 bodyOrigin() const;
    glm::mat3 bodyBasis() const;
    Suspension suspension;
    float wheelTravel(int part) const {
        return std::clamp(suspension.offset[part] + response.wheelTravel(part), -12.f, 12.f);
    }
    static constexpr int energyLimit = 4096;
    int specialEnergy = energyLimit;
    bool jumpHeld = false, fallen = false;
    Transmission transmission;
    Inventory inventory;
    float iconAngle = 0;
    Vitals vitals;
    // Nonfatal player hits in this step, in contact order.
    std::vector<int> playerHits;
    std::vector<uint8_t> rumbleRequests;
    void vibrate(uint8_t preset) {
        if (!model)
            rumbleRequests.push_back(preset);
    }
    void impulseFeedback(vec3 impulse);
    void specialFeedback(const CarModel&);
    bool takeDamage(int amount, int source);
    std::optional<vec3> fatalImpact;
    vec3 pivot(const Scene&) const;
    int turboDelay = -1;
    int invisible = 0, frozen = 0, gunDelay = 0;
    // Sprite lifetime and animation advance independently at 30 Hz.
    int burnTicks = 0;
    unsigned burnAge = 0, burnVoice = 0;
    bool rightSide = false, triggerHeld = false;
    std::optional<vec3> muzzleFlash;
    std::array<float, 4> spin{};
    size_t spawn = 0, model = 0;
    vec3 forward() const;
    vec3 aimAxis(bool rear = false) const;
    int collisionRadius(const Scene&) const;
    bool touches(const Scene&, vec3 point, float radius) const;
    void reset(const Scene&, size_t slot, size_t modelIndex = 0);
    void step(const Scene&, Controls, bool jumpPaid = false);
    static constexpr float dt = 1.f / 60;
};
} // namespace tm3
